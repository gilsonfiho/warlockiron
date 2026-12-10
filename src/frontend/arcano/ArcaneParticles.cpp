#include "arcano/ArcaneParticles.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

Color mix(Color a, Color b, float t) {
    auto m = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t);
    };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), 255};
}

} // namespace

float ArcaneParticles::rand01() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return static_cast<float>((rng_ >> 8) & 0xFFFFu) / 65536.0f;
}

void ArcaneParticles::init(int capacidade) {
    pool_.assign(static_cast<size_t>(std::max(16, capacidade)), Particle{});
    for (Particle& p : pool_) p.vida = 0.0f;
    proximo_ = 0;
    vivas_ = 0;
}

void ArcaneParticles::clear() {
    for (Particle& p : pool_) p.vida = 0.0f;
    vivas_ = 0;
}

void ArcaneParticles::spawn(const Particle& p) {
    if (pool_.empty()) return;
    // Procura uma vaga livre perto do cursor; senão sobrescreve a mais antiga.
    for (size_t i = 0; i < 8; ++i) {
        Particle& q = pool_[(proximo_ + i) % pool_.size()];
        if (q.vida <= 0.0f) {
            q = p;
            proximo_ = (proximo_ + i + 1) % pool_.size();
            return;
        }
    }
    pool_[proximo_] = p;
    proximo_ = (proximo_ + 1) % pool_.size();
}

void ArcaneParticles::burst(Vector3 pos, int n, Color a, Color b, float velocidade, float subida) {
    for (int i = 0; i < n; ++i) {
        Particle p;
        const float ang = rand01() * 6.2831853f;
        const float v = velocidade * (0.4f + 0.6f * rand01());
        p.pos = {pos.x, pos.y + rand01() * 0.3f, pos.z};
        p.vel = {std::cos(ang) * v, subida * (0.5f + rand01()), std::sin(ang) * v};
        p.cor = mix(a, b, rand01());
        p.vidaTotal = p.vida = 0.8f + rand01() * 0.9f;
        p.tamanho = 0.05f + rand01() * 0.07f;
        p.fase = rand01() * 6.28f;
        p.tipo = Kind::Faisca;
        spawn(p);
    }
}

void ArcaneParticles::update(float dt) {
    int vivas = 0;
    for (Particle& p : pool_) {
        if (p.vida <= 0.0f) continue;
        p.vida -= dt;
        if (p.vida <= 0.0f) continue;
        ++vivas;
        switch (p.tipo) {
            case Kind::Vagalume: {
                // Passeio aleatório suave.
                const float t = p.vidaTotal - p.vida;
                p.vel.x += std::sin(t * 1.7f + p.fase) * 0.9f * dt;
                p.vel.z += std::cos(t * 1.3f + p.fase * 1.7f) * 0.9f * dt;
                p.vel.y += std::sin(t * 2.1f + p.fase * 0.6f) * 0.7f * dt;
                const float drag = std::exp(-1.1f * dt);
                p.vel = Vector3Scale(p.vel, drag);
                p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
                if (p.pos.y < 0.3f) p.vel.y += 1.5f * dt;
                break;
            }
            case Kind::Poeira:
                p.vel = Vector3Scale(p.vel, std::exp(-0.8f * dt));
                p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
                break;
            case Kind::Faisca:
                p.vel.y -= 0.9f * dt;
                p.vel = Vector3Scale(p.vel, std::exp(-1.6f * dt));
                p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
                break;
            case Kind::Aura:
                p.vel.y += 0.15f * dt;
                p.pos = Vector3Add(p.pos, Vector3Scale(p.vel, dt));
                break;
            case Kind::Espiral:
                p.ang += p.velAng * dt;
                p.pos.x = p.cx + std::cos(p.ang) * p.raio;
                p.pos.z = p.cz + std::sin(p.ang) * p.raio;
                p.pos.y += p.vel.y * dt;
                p.raio = std::max(0.05f, p.raio + p.vel.x * dt);
                break;
        }
    }
    vivas_ = vivas;
}

void ArcaneParticles::draw(const Camera3D& cam, Texture2D ponto, float distMax) const {
    if (vivas_ == 0) return;
    const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, cam.up));
    const Vector3 up = Vector3CrossProduct(right, fwd);
    const float d2max = distMax * distMax;

    rlSetTexture(ponto.id);
    rlBegin(RL_QUADS);
    for (const Particle& p : pool_) {
        if (p.vida <= 0.0f) continue;
        const Vector3 d = Vector3Subtract(p.pos, cam.position);
        if (d.x * d.x + d.y * d.y + d.z * d.z > d2max) continue;
        if (Vector3DotProduct(d, fwd) < -0.5f) continue;
        const float t = 1.0f - p.vida / p.vidaTotal;  // 0 nasce, 1 morre
        float a = std::min(1.0f, t * 6.0f) * std::min(1.0f, (1.0f - t) * 3.0f);
        if (p.tipo == Kind::Vagalume) {
            // Pisca devagar, como vagalume de verdade.
            a *= 0.25f + 0.75f * std::pow(0.5f + 0.5f * std::sin((p.vidaTotal - p.vida) * 3.2f + p.fase), 2.0f);
        } else if (p.tipo == Kind::Poeira || p.tipo == Kind::Aura) {
            a *= 0.55f + 0.45f * std::sin((p.vidaTotal - p.vida) * 5.0f + p.fase);
        }
        if (a < 0.02f) continue;
        const float s = p.tamanho * (p.tipo == Kind::Faisca ? (1.0f - 0.5f * t) : 1.0f);
        const Vector3 r = Vector3Scale(right, s);
        const Vector3 u = Vector3Scale(up, s);
        const Vector3 c = p.pos;
        rlColor4ub(p.cor.r, p.cor.g, p.cor.b, static_cast<unsigned char>(a * 255.0f));
        rlTexCoord2f(0.0f, 0.0f);
        rlVertex3f(c.x - r.x + u.x, c.y - r.y + u.y, c.z - r.z + u.z);
        rlTexCoord2f(0.0f, 1.0f);
        rlVertex3f(c.x - r.x - u.x, c.y - r.y - u.y, c.z - r.z - u.z);
        rlTexCoord2f(1.0f, 1.0f);
        rlVertex3f(c.x + r.x - u.x, c.y + r.y - u.y, c.z + r.z - u.z);
        rlTexCoord2f(1.0f, 0.0f);
        rlVertex3f(c.x + r.x + u.x, c.y + r.y + u.y, c.z + r.z + u.z);
    }
    rlEnd();
    rlSetTexture(0);
    rlDrawRenderBatchActive();
}

} // namespace warlock::fe
