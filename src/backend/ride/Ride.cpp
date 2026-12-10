#include "ride/Ride.hpp"

#include <algorithm>
#include <cmath>

#include "world/Collision.hpp"
#include "world/World.hpp"

namespace warlock {

RideParams parseRideParams(const Json& j, const RideParams& base) {
    RideParams p = base;
    if (!j.is_object()) return p;
    p.velocidadeMax = std::max(0.5f, j.value("velocidade_max", p.velocidadeMax));
    p.re = std::max(0.0f, j.value("re", p.re));
    p.aceleracao = std::max(0.1f, j.value("aceleracao", p.aceleracao));
    p.frenagem = std::max(0.1f, j.value("frenagem", p.frenagem));
    p.atrito = std::max(0.0f, j.value("atrito", p.atrito));
    p.freioMao = std::max(0.0f, j.value("freio_mao", p.freioMao));
    p.giro = std::max(0.0f, j.value("giro", p.giro));
    p.velocidadeGiroPleno = std::max(0.1f, j.value("velocidade_giro_pleno", p.velocidadeGiroPleno));
    p.perdaBatida = clampf(j.value("perda_batida", p.perdaBatida), 0.0f, 1.0f);
    return p;
}

namespace {
float approach(float v, float alvo, float passo) {
    if (v < alvo) return std::min(alvo, v + passo);
    return std::max(alvo, v - passo);
}
} // namespace

float stepRide(RideBody& b, const RideParams& p, const RideControl& c, float dt, const World& world) {
    const float acel = clampf(c.acelerar, -1.0f, 1.0f);
    const float virar = clampf(c.virar, -1.0f, 1.0f);
    // Acelerador: no sentido do movimento acelera; contra ele freia; parado, sai de ré.
    if (c.freioMao) {
        b.vel = approach(b.vel, 0.0f, p.freioMao * dt);
    } else if (std::fabs(acel) > 0.05f) {
        const bool contra = (acel > 0.0f && b.vel < -0.2f) || (acel < 0.0f && b.vel > 0.2f);
        if (contra) b.vel = approach(b.vel, 0.0f, p.frenagem * std::fabs(acel) * dt);
        else b.vel = approach(b.vel, acel > 0.0f ? p.velocidadeMax * acel : -p.re * -acel, p.aceleracao * dt);
    } else {
        b.vel = approach(b.vel, 0.0f, p.atrito * dt);
    }
    // Volante: gira com a velocidade (parado não gira); de ré inverte. Direita reduz o yaw.
    const float fator = clampf(std::fabs(b.vel) / p.velocidadeGiroPleno, 0.0f, 1.0f);
    const float sentido = b.vel >= 0.0f ? 1.0f : -1.0f;
    b.yaw -= virar * p.giro * fator * sentido * (c.freioMao ? 1.4f : 1.0f) * dt;

    const Vec3 f = directionFromYaw(b.yaw);
    b.pos = b.pos + f * (b.vel * dt);

    // Colisão: três círculos ao longo do comprimento contra os prédios.
    const float raio = b.meiaLargura;
    const float meio = std::max(0.0f, b.meioComprimento - raio);
    const float antes = b.vel;
    for (int k = -1; k <= 1; ++k) {
        Vec3 c0 = b.pos + f * (meio * static_cast<float>(k));
        for (const AABB& box : world.colliders()) {
            if (box.max.y < 0.3f) continue;  // meio-fio, placas baixas
            Vec3 n;
            Vec3 q = c0;
            if (!resolveCircleAABB(q, raio, box, &n)) continue;
            const Vec3 d = q - c0;
            b.pos = b.pos + d;
            c0 = q;
            // Bateu de frente (ou de ré na traseira): perde velocidade.
            const float contra = dot(f * (b.vel >= 0.0f ? 1.0f : -1.0f), n);
            if (contra < -0.3f) b.vel *= 1.0f - (1.0f - p.perdaBatida) * std::min(1.0f, -contra);
        }
    }
    const AABB& lim = world.bounds();
    if (lim.max.x > lim.min.x) {
        const float m = b.meioComprimento;
        const Vec3 antesPos = b.pos;
        b.pos.x = clampf(b.pos.x, lim.min.x + m, lim.max.x - m);
        b.pos.z = clampf(b.pos.z, lim.min.z + m, lim.max.z - m);
        if (lengthXZ(b.pos - antesPos) > 1e-4f) b.vel *= p.perdaBatida;
    }
    return std::fabs(antes - b.vel);
}

bool pushOutOfBox(Vec3& p, float raio, const Vec3& centro, float yaw, float meiaLargura, float meioComprimento,
                  Vec3* normal) {
    const Vec3 f = directionFromYaw(yaw);
    const Vec3 r{-f.z, 0.0f, f.x};
    const Vec3 d{p.x - centro.x, 0.0f, p.z - centro.z};
    const float lf = dot(d, f), lr = dot(d, r);
    const float pf = meioComprimento + raio - std::fabs(lf);
    const float pr = meiaLargura + raio - std::fabs(lr);
    if (pf <= 0.0f || pr <= 0.0f) return false;
    Vec3 n = pr < pf ? r * (lr >= 0.0f ? 1.0f : -1.0f) : f * (lf >= 0.0f ? 1.0f : -1.0f);
    p = p + n * std::min(pr, pf);
    if (normal) *normal = n;
    return true;
}

Vec3 rideExitPoint(const RideBody& b, float raio, const World& world) {
    const Vec3 f = directionFromYaw(b.yaw);
    const Vec3 dir{-f.z, 0.0f, f.x};  // direita da tela de quem olha para a frente
    const float lado = b.meiaLargura + raio + 0.35f;
    const float ponta = b.meioComprimento + raio + 0.4f;
    const Vec3 opcoes[4] = {b.pos - dir * lado, b.pos + dir * lado, b.pos - f * ponta, b.pos + f * ponta};
    for (const Vec3& o : opcoes) {
        bool livre = true;
        for (const AABB& box : world.colliders()) {
            if (box.max.y < 0.3f) continue;
            Vec3 q = o;
            if (resolveCircleAABB(q, raio, box)) {
                livre = false;
                break;
            }
        }
        const AABB& lim = world.bounds();
        if (livre && lim.max.x > lim.min.x && !lim.containsXZ(o)) livre = false;
        if (livre) return o;
    }
    return opcoes[0];
}

} // namespace warlock
