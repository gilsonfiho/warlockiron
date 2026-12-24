#include "traffic/TrafficRenderer.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {

namespace {
constexpr float kDistMax = 140.0f;
constexpr size_t kPontosRastro = 16;
Color cor(const Rgb& c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
// Estacionado fica com o vidro escuro: não há ninguém dentro para mostrar.
bool temMotorista(const Vehicle& v, const VehicleType& t) {
    return t.piloto.visivel && v.controle != VehicleControl::Estacionado;
}
} // namespace

float TrafficRenderer::flutua(const Vehicle& v, const VehicleType& t, float tempo) {
    return t.levitacao > 0.0f ? t.levitacao + 0.06f * std::sin(tempo * 2.2f + static_cast<float>(v.id)) : 0.0f;
}

void TrafficRenderer::update(float dt, const TrafficSystem& traffic) {
    if (!traffic.defs()) return;
    for (const Vehicle& v : traffic.vehicles()) {
        const VehicleType& t = traffic.type(v);
        if (!t.rastro) continue;
        Rastro& r = rastros_[v.id];
        r.acumulado += dt;
        if (r.acumulado < 0.04f) continue;
        r.acumulado = 0.0f;
        const Vec3 f = directionFromYaw(v.yaw);
        const Vec3 p = v.pos - f * (v.meioComprimento * 0.95f);
        r.pontos.push_back(Vector3{p.x, p.y + 0.55f + t.levitacao, p.z});
        if (r.pontos.size() > kPontosRastro) r.pontos.erase(r.pontos.begin());
    }
}

void TrafficRenderer::draw(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city, Environment& env,
                           float tempo) const {
    if (!traffic.defs()) return;
    std::vector<const Vehicle*> perto;
    for (const Vehicle& v : traffic.vehicles()) {
        const float dx = v.pos.x - cam.position.x, dz = v.pos.z - cam.position.z;
        if (dx * dx + dz * dz < kDistMax * kDistMax) perto.push_back(&v);
    }
    // Modelos (iluminados pela cena).
    for (const Vehicle* v : perto) {
        const VehicleType& t = traffic.type(*v);
        city.drawModel(t.modelo, Vector3{v->pos.x, v->pos.y + flutua(*v, t, tempo), v->pos.z}, v->yaw, env,
                       t.levitacao > 0.0f ? 0.05f : 0.0f, temMotorista(*v, t));
    }
    // Brilhos (aditivos, sem escrever profundidade).
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Vehicle* v : perto) {
        const VehicleType& t = traffic.type(*v);
        const float h = flutua(*v, t, tempo);
        const Vec3 f = directionFromYaw(v->yaw);
        const Vec3 r{-f.z, 0.0f, f.x};
        // Neon sob o chassi.
        rlPushMatrix();
        rlTranslatef(v->pos.x, v->pos.y + 0.03f + h * 0.15f, v->pos.z);
        rlRotatef(v->yaw * RAD2DEG, 0.0f, 1.0f, 0.0f);
        DrawCube(Vector3{0, 0, 0}, v->meiaLargura * 2.1f, 0.01f, v->meioComprimento * 2.0f,
                 cor(t.neon, t.levitacao > 0.0f ? 0.45f : 0.3f));
        DrawCube(Vector3{0, 0, 0}, v->meiaLargura * 1.3f, 0.012f, v->meioComprimento * 1.5f, cor(t.neon, 0.35f));
        rlPopMatrix();
        // Faróis e lanternas.
        const float yl = v->pos.y + h + 0.6f;
        for (int lado = -1; lado <= 1; lado += 2) {
            const float x = v->meiaLargura * 0.65f * static_cast<float>(lado);
            const Vec3 frente = v->pos + f * (v->meioComprimento * 0.98f) + r * x;
            const Vec3 tras = v->pos - f * (v->meioComprimento * 0.98f) + r * x;
            DrawSphere(Vector3{frente.x, yl, frente.z}, 0.09f, Color{255, 240, 210, 230});
            DrawSphere(Vector3{tras.x, yl, tras.z}, v->freando ? 0.1f : 0.07f, Color{255, 30, 40, static_cast<unsigned char>(v->freando ? 255 : 150)});
        }
        // Núcleo rúnico: anéis girando sob o veículo.
        if (t.runico) {
            const Vector3 c{v->pos.x, v->pos.y + h * 0.4f + 0.05f, v->pos.z};
            const float puls = 0.5f + 0.3f * std::sin(tempo * 4.0f + static_cast<float>(v->id));
            DrawCircle3D(c, v->meiaLargura * 1.1f, Vector3{1, 0, 0}, 90.0f, cor(t.neon, puls));
            DrawCircle3D(c, v->meiaLargura * 0.75f, Vector3{1, 0, 0}, 90.0f, cor(t.neon, puls * 0.8f));
            for (int k = 0; k < 6; ++k) {  // traços de runa no anel
                const float a = tempo * 1.5f + static_cast<float>(k) * PI / 3.0f;
                const float r0 = v->meiaLargura * 0.75f, r1 = v->meiaLargura * 1.1f;
                DrawLine3D(Vector3{c.x + std::sin(a) * r0, c.y, c.z + std::cos(a) * r0},
                           Vector3{c.x + std::sin(a + 0.25f) * r1, c.y, c.z + std::cos(a + 0.25f) * r1}, cor(t.neon, puls));
            }
        }
        // Rastro de luz.
        if (t.rastro) {
            const auto it = rastros_.find(v->id);
            if (it != rastros_.end() && v->vel > 1.0f) {
                const auto& pts = it->second.pontos;
                for (size_t k = 1; k < pts.size(); ++k) {
                    const float a = static_cast<float>(k) / static_cast<float>(pts.size());
                    DrawLine3D(pts[k - 1], pts[k], cor(t.neon, a * 0.9f));
                    const Vector3 b0{pts[k - 1].x, pts[k - 1].y - 0.12f, pts[k - 1].z};
                    const Vector3 b1{pts[k].x, pts[k].y - 0.12f, pts[k].z};
                    DrawLine3D(b0, b1, cor(t.neon, a * 0.5f));
                }
            }
        }
    }
    EndBlendMode();
    rlEnableDepthMask();
}

void TrafficRenderer::drawWheel(Vector3 pos, float yaw, const VehicleSeat& lugar) {
    constexpr int kGomos = 20;
    constexpr float kInclina = 25.0f * DEG2RAD;  // o topo do aro se afasta do motorista
    const float s = std::sin(yaw), c = std::cos(yaw);
    auto mundo = [&](float x, float y, float z) {
        return Vector3{pos.x + x * c + z * s, pos.y + y, pos.z - x * s + z * c};
    };
    const float cx = lugar.assento.x, cy = lugar.mao.y, cz = lugar.mao.z, raio = lugar.volante;
    auto aro = [&](float a) {
        const float sobe = std::sin(a) * raio;
        return mundo(cx + std::cos(a) * raio, cy + sobe * std::cos(kInclina), cz + sobe * std::sin(kInclina));
    };
    const Color borracha{150, 155, 170, 255}, metal{95, 100, 112, 255};
    for (int k = 0; k < kGomos; ++k) {
        const float a0 = 2.0f * PI * static_cast<float>(k) / kGomos, a1 = 2.0f * PI * static_cast<float>(k + 1) / kGomos;
        DrawCylinderEx(aro(a0), aro(a1), 0.022f, 0.022f, 8, borracha);
    }
    const Vector3 cubo = mundo(cx, cy, cz);
    for (const float a : {0.0f, PI, 1.5f * PI}) DrawCylinderEx(cubo, aro(a), 0.014f, 0.014f, 6, metal);
    DrawSphere(cubo, 0.045f, metal);
    DrawCylinderEx(cubo, mundo(cx, cy - 0.18f, cz + 0.28f), 0.018f, 0.022f, 8, metal);  // coluna
}

void TrafficRenderer::drawGlass(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city,
                                Environment& env, float tempo) const {
    if (!traffic.defs()) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    for (const Vehicle& v : traffic.vehicles()) {
        const float dx = v.pos.x - cam.position.x, dz = v.pos.z - cam.position.z;
        const VehicleType& t = traffic.type(v);
        if (dx * dx + dz * dz >= kDistMax * kDistMax || !temMotorista(v, t)) continue;
        city.drawGlass(t.modelo, Vector3{v.pos.x, v.pos.y + flutua(v, t, tempo), v.pos.z}, v.yaw, env);
    }
    EndBlendMode();
    rlEnableDepthMask();
}

} // namespace warlock::fe
