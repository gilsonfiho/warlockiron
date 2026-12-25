#include "ability/AbilityFx.hpp"

#include <algorithm>
#include <cmath>

#include "ability/AbilityView.hpp"
#include "rlgl.h"

namespace warlock::fe {

namespace {
constexpr float kDuracaoPulso = 0.7f;
Color rgb(const std::array<uint8_t, 3>& c, float a) {
    return Color{c[0], c[1], c[2], static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

// Número fixo em [0, 1) por partícula: o efeito não precisa guardar estado.
float acaso(int i, int k) {
    const float v = std::sin(static_cast<float>(i) * 12.9898f + static_cast<float>(k) * 78.233f) * 43758.5453f;
    return v - std::floor(v);
}

void vertice(const Vector3& v, Color c) {
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(v.x, v.y, v.z);
}

// Quadrilátero com uma cor em cada lado (a-b e c-d).
void faixa(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d, Color ab, Color cd) {
    vertice(a, ab); vertice(b, ab); vertice(c, cd);
    vertice(a, ab); vertice(c, cd); vertice(d, cd);
}

void faisca(const Vector3& p, float r, Color c) { DrawSphereEx(p, r, 4, 6, c); }

// Área ou cone: luz no chão que se abre até o alcance, parede de energia na borda e faíscas subindo.
void drawOnda(const Vector3& o, float yaw, float alcance, float angulo, float k, Color cor) {
    const float some = 1.0f - k;
    const float r = alcance * (1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k));  // abre rápido e assenta
    const float meio = std::min(angulo, 360.0f) * 0.5f * DEG2RAD;
    const int n = std::max(8, static_cast<int>(angulo / 7.5f));
    const auto em = [&](float a, float raio, float y) {
        return Vector3{o.x + std::sin(a) * raio, o.y + y, o.z + std::cos(a) * raio};
    };
    const float altura = (0.45f + 0.09f * alcance) * some;
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < n; ++i) {
        const float a0 = yaw - meio + 2.0f * meio * static_cast<float>(i) / static_cast<float>(n);
        const float a1 = yaw - meio + 2.0f * meio * static_cast<float>(i + 1) / static_cast<float>(n);
        // chão: quase apagado no centro, forte perto da borda
        faixa(em(a0, r * 0.15f, 0), em(a1, r * 0.15f, 0), em(a1, r * 0.8f, 0), em(a0, r * 0.8f, 0), Fade(cor, 0.0f), Fade(cor, 0.22f * some));
        faixa(em(a0, r * 0.8f, 0), em(a1, r * 0.8f, 0), em(a1, r, 0), em(a0, r, 0), Fade(cor, 0.22f * some), Fade(cor, 0.75f * some));
        // parede de luz
        faixa(em(a0, r, 0), em(a1, r, 0), em(a1, r * 1.03f, altura), em(a0, r * 1.03f, altura), Fade(cor, 0.6f * some), Fade(cor, 0.0f));
    }
    rlEnd();
    const int faiscas = std::min(48, 10 + static_cast<int>(alcance * angulo / 60.0f));
    for (int i = 0; i < faiscas; ++i) {
        const float a = yaw - meio + 2.0f * meio * acaso(i, 1);
        const float raio = r * (0.3f + 0.7f * acaso(i, 2));
        const float y = 0.1f + k * (0.6f + 1.8f * acaso(i, 3));
        faisca(em(a, raio, y), (0.03f + 0.05f * acaso(i, 4)) * some, Fade(i % 3 == 0 ? WHITE : cor, some));
    }
}

// Tiro: sai do lado da mão, corre até o alcance e deixa um rastro que se desfaz.
void drawFeixe(const Vector3& o, float yaw, float alcance, float k, Color cor) {
    const Vector3 dir{std::sin(yaw), 0.0f, std::cos(yaw)};
    const Vector3 lado{-dir.z * 0.35f, 0.0f, dir.x * 0.35f};
    // a mão fica ao lado do corpo; o traço converge para a mira no fim do alcance
    const auto em = [&](float d) {
        const float m = 1.0f - std::min(1.0f, d / alcance);
        return Vector3{o.x + dir.x * d + lado.x * m, o.y + 1.15f, o.z + dir.z * d + lado.z * m};
    };
    const float ponta = 0.5f + (alcance - 0.5f) * std::min(1.0f, k * 2.6f);
    const float cauda = 0.5f + (alcance - 0.5f) * std::max(0.0f, (k - 0.35f) / 0.65f);
    const float some = 1.0f - k;
    if (ponta > cauda) {
        DrawCylinderEx(em(cauda), em(ponta), 0.03f, 0.05f, 8, Fade(WHITE, 0.9f * some));
        DrawCylinderEx(em(cauda), em(ponta), 0.07f, 0.12f, 10, Fade(cor, 0.7f * some));
        DrawCylinderEx(em(cauda), em(ponta), 0.14f, 0.26f, 12, Fade(cor, 0.22f * some));
        const int n = 8 + static_cast<int>(alcance * 2.0f);
        for (int i = 0; i < n; ++i) {  // faíscas em espiral em volta do traço
            const float d = cauda + (ponta - cauda) * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
            const float a = d * 2.4f + k * 14.0f;
            const float r = 0.16f + 0.30f * k;
            Vector3 q = em(d);
            q.x += -dir.z * std::cos(a) * r;
            q.z += dir.x * std::cos(a) * r;
            q.y += std::sin(a) * r;
            faisca(q, 0.045f * some, Fade(i % 2 ? cor : WHITE, some));
        }
    }
    const Vector3 boca = em(0.5f);
    faisca(boca, 0.20f * some, Fade(cor, 0.6f * some));
    const float estouro = std::clamp((k - 0.3f) / 0.4f, 0.0f, 1.0f);
    if (estouro > 0.0f && estouro < 1.0f) {
        DrawSphereEx(em(alcance), 0.2f + 0.7f * estouro, 8, 12, Fade(cor, 0.35f * (1.0f - estouro)));
        DrawSphereEx(em(alcance), 0.1f + 0.3f * estouro, 8, 12, Fade(WHITE, 0.5f * (1.0f - estouro)));
    }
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
    rlDrawRenderBatchActive();  // o que já estava no lote sai com o estado antigo
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Pulso& p : pulsos_) {
        if (p.feixe) drawFeixe(p.pos, p.yaw, p.alcance, p.t / kDuracaoPulso, p.cor);
        else drawOnda(p.pos, p.yaw, p.alcance, p.angulo, p.t / kDuracaoPulso, p.cor);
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
    rlEnableBackfaceCulling();
}

} // namespace warlock::fe
