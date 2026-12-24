#include "ability/AbilityFx.hpp"

#include <algorithm>
#include <cmath>

#include "ability/AbilityView.hpp"
#include "rlgl.h"

namespace warlock::fe {

namespace {
constexpr float kDuracaoPulso = 0.55f;
Color rgb(const std::array<uint8_t, 3>& c, float a) {
    return Color{c[0], c[1], c[2], static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
} // namespace

void AbilityFx::reset() {
    pulsos_.clear();
    primeiro_ = true;
}

void AbilityFx::update(float dt, const World& world, const AbilityDatabase& db) {
    for (Pulso& p : pulsos_) p.t += dt;
    pulsos_.erase(std::remove_if(pulsos_.begin(), pulsos_.end(), [](const Pulso& p) { return p.t >= kDuracaoPulso; }),
                  pulsos_.end());
    const Entity* e = world.player();
    if (!e) return;
    const unsigned usos = e->habilidades.usos;
    if (primeiro_ || usos < usosVistos_) {  // novo jogo ou save carregado
        primeiro_ = false;
        usosVistos_ = usos;
        return;
    }
    if (usos == usosVistos_) return;
    usosVistos_ = usos;
    const AbilityDef* a = db.find(e->habilidades.ultima);
    if (!a) return;
    Pulso p;
    p.pos = Vector3{e->pos.x, e->pos.y + 0.08f, e->pos.z};
    p.yaw = e->yaw;
    const AbilityEffect& f = a->efeito;
    p.alcance = f.raio > 0.0f ? f.raio : (f.alcance > 0.0f ? f.alcance : 1.6f);
    p.angulo = f.raio > 0.0f || f.alcance <= 0.0f ? 360.0f : f.angulo;
    p.feixe = abilityIcon(*a) == AbilityIcon::Tiro && f.angulo <= 30.0f;
    p.cor = rgb(a->cor, 1.0f);
    pulsos_.push_back(p);
}

void AbilityFx::draw(const World& world, const AbilityDatabase& db, float tempo) const {
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Pulso& p : pulsos_) {
        const float k = p.t / kDuracaoPulso;
        const float r = p.alcance * (0.25f + 0.75f * std::sqrt(k));
        const Color c = Fade(p.cor, 1.0f - k);
        if (p.feixe) {  // tiro: um traço de luz que corre até o alcance
            const Vector3 dir{std::sin(p.yaw), 0.0f, std::cos(p.yaw)};
            const auto em = [&](float d) { return Vector3{p.pos.x + dir.x * d, p.pos.y + 1.1f, p.pos.z + dir.z * d}; };
            const float cabeca = p.alcance * std::min(1.0f, k * 2.2f);
            const float cauda = p.alcance * std::max(0.0f, k * 2.2f - 0.45f) * 0.7f;
            if (cabeca > cauda) {
                DrawCylinderEx(em(0.4f + cauda), em(0.4f + cabeca), 0.02f, 0.10f * (1.0f - 0.5f * k), 8, c);
                DrawCylinderEx(em(0.4f + cauda), em(0.4f + cabeca), 0.05f, 0.24f * (1.0f - 0.5f * k), 8, Fade(c, 0.25f * (1.0f - k)));
            }
            DrawSphere(em(0.4f + cabeca), 0.16f * (1.0f - k), Fade(WHITE, 1.0f - k));
        } else if (p.angulo >= 359.0f) {
            for (int i = 0; i < 3; ++i) DrawCircle3D(p.pos, r - i * 0.12f, Vector3{1, 0, 0}, 90.0f, Fade(c, 1.0f - i * 0.3f));
        } else {
            // Leque do cone: linhas do centro até o arco.
            const float meio = p.angulo * 0.5f * DEG2RAD;
            const int n = 10;
            Vector3 ant{};
            for (int i = 0; i <= n; ++i) {
                const float a = p.yaw - meio + (2.0f * meio) * static_cast<float>(i) / n;
                const Vector3 q{p.pos.x + std::sin(a) * r, p.pos.y, p.pos.z + std::cos(a) * r};
                if (i == 0 || i == n) DrawLine3D(p.pos, q, c);
                if (i > 0) DrawLine3D(ant, q, c);
                ant = q;
            }
            DrawCylinderEx(p.pos, Vector3{p.pos.x + std::sin(p.yaw) * r, p.pos.y + 0.9f, p.pos.z + std::cos(p.yaw) * r},
                           0.05f, 0.18f * (1.0f - k), 6, Fade(c, 0.6f));
        }
    }
    for (const Entity& e : world.entities()) {
        if (!e.combate.vivo) continue;
        const Vector3 pe{e.pos.x, e.pos.y, e.pos.z};
        // Aura dos bônus ativos (cor da habilidade, anéis girando nos pés).
        for (const AbilityBuff& b : e.habilidades.buffs) {
            const AbilityDef* a = db.find(b.id);
            if (!a) continue;
            const float fim = std::min(1.0f, b.tempo / 0.5f);
            const float puls = 0.55f + 0.25f * std::sin(tempo * 6.0f);
            for (int i = 0; i < 2; ++i) {
                const float h = std::fmod(tempo * 0.8f + i * 0.5f, 1.0f) * e.altura;
                DrawCircle3D(Vector3{pe.x, pe.y + h + 0.05f, pe.z}, e.raio + 0.25f, Vector3{1, 0, 0}, 90.0f,
                             rgb(a->cor, puls * fim * (1.0f - h / e.altura)));
            }
            if (a->efeito.invulneravel) {
                DrawSphereWires(Vector3{pe.x, pe.y + e.altura * 0.55f, pe.z}, e.altura * 0.62f, 8, 12, rgb(a->cor, 0.35f * fim));
            }
        }
        // Alvo marcado: losango vermelho sobre a cabeça.
        if (e.combate.marca > 0.0f) {
            const float y = e.pos.y + e.altura * e.escala + 0.45f + 0.06f * std::sin(tempo * 4.0f);
            const float g = tempo * 2.0f;
            const float d = 0.16f;
            const Vector3 t{pe.x, y + d, pe.z}, b{pe.x, y - d, pe.z};
            const Vector3 l{pe.x + std::cos(g) * d, y, pe.z + std::sin(g) * d};
            const Vector3 r{pe.x - std::cos(g) * d, y, pe.z - std::sin(g) * d};
            const Color c{255, 60, 90, 230};
            DrawLine3D(t, l, c); DrawLine3D(l, b, c); DrawLine3D(b, r, c); DrawLine3D(r, t, c);
            DrawCircle3D(pe, e.raio + 0.15f, Vector3{1, 0, 0}, 90.0f, Fade(c, 0.6f));
        }
    }
    EndBlendMode();
    rlEnableDepthMask();
}

} // namespace warlock::fe
