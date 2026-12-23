#include "campaign/ArenaFx.hpp"

#include <cmath>

#include "raylib.h"
#include "rlgl.h"

namespace warlock::fe {

namespace {

constexpr int kLados = 48;
constexpr float kAltura = 24.0f;
constexpr float kFolga = 14.0f;  // parede além do raio jogável, para a câmera não atravessar

Vector3 noCirculo(const Vec3& c, float raio, int i, float y) {
    const float a = 2.0f * PI * static_cast<float>(i) / kLados;
    return {c.x + std::cos(a) * raio, y, c.z + std::sin(a) * raio};
}

// Faixa entre dois anéis (raios e alturas próprios), com face para os dois lados.
void faixa(const Vec3& c, float r0, float y0, Color c0, float r1, float y1, Color c1) {
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < kLados; ++i) {
        const Vector3 a = noCirculo(c, r0, i, y0), b = noCirculo(c, r0, i + 1, y0);
        const Vector3 d = noCirculo(c, r1, i, y1), e = noCirculo(c, r1, i + 1, y1);
        auto v = [](const Vector3& p, Color cor) {
            rlColor4ub(cor.r, cor.g, cor.b, cor.a);
            rlVertex3f(p.x, p.y, p.z);
        };
        v(a, c0), v(b, c0), v(e, c1);
        v(a, c0), v(e, c1), v(d, c1);
    }
    rlEnd();
}

} // namespace

void drawArenaRoom(const BossDef& def, float tempo) {
    const Vec3 c = def.centro;
    const float parede = def.raio + kFolga;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    faixa(c, 0.01f, 0.01f, {26, 20, 44, 255}, parede, 0.01f, {10, 9, 20, 255});           // chão
    faixa(c, parede, 0.0f, {34, 24, 58, 255}, parede, kAltura, {6, 5, 12, 255});          // parede
    faixa(c, parede, kAltura, {6, 5, 12, 255}, 0.01f, kAltura + 6.0f, {2, 2, 6, 255});    // teto
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();

    const Vector3 eixo{1, 0, 0};
    const float pulso = std::fmod(tempo, 6.3f) / 6.3f;  // o mesmo compasso dos portais, dez vezes mais rápido
    for (int k = 1; k <= 3; ++k) {
        DrawCircle3D({c.x, 0.04f, c.z}, def.raio * static_cast<float>(k) / 3.0f, eixo, 90.0f, Color{120, 80, 190, 200});
    }
    DrawCircle3D({c.x, 0.05f, c.z}, def.raio * pulso, eixo, 90.0f, Fade(Color{220, 140, 255, 255}, 1.0f - pulso));
    for (int i = 0; i < 7; ++i) {  // sete pilares: uma lua acesa em cada
        const float a = 2.0f * PI * static_cast<float>(i) / 7.0f;
        const Vector3 p{c.x + std::cos(a) * (def.raio + 3.0f), 0.0f, c.z + std::sin(a) * (def.raio + 3.0f)};
        DrawCylinder(p, 0.35f, 0.7f, 7.0f, 8, Color{38, 32, 60, 255});
        DrawCylinderWires(p, 0.35f, 0.7f, 7.0f, 8, Color{120, 90, 180, 255});
        const float y = 8.0f + 0.25f * std::sin(tempo * 1.3f + static_cast<float>(i));
        DrawSphere({p.x, y, p.z}, 0.45f, i % 2 ? Color{255, 190, 250, 255} : Color{150, 230, 255, 255});
    }
    // A passagem: anéis girando na parede atrás de onde o chefe surge.
    const Vector3 porta{c.x, 6.0f, c.z + def.raio + 8.0f};
    for (int k = 0; k < 6; ++k) {
        const float r = 1.0f + static_cast<float>(k) * 0.8f + 0.2f * std::sin(tempo * 2.0f + static_cast<float>(k));
        DrawCircle3D(porta, r, {0, 0, 1}, tempo * (k % 2 ? 20.0f : -14.0f), k % 2 ? Color{255, 80, 220, 255} : Color{80, 220, 255, 255});
    }
}

void drawBossTelegraph(const BossStrike& golpe, float progresso) {
    const Vec3& p = golpe.centro;
    const float fora = golpe.ataque.raio;
    const float dentro = golpe.ataque.tipo == BossAttackType::Anel ? golpe.ataque.raioInterno : 0.01f;
    const float t = std::fmin(std::fmax(progresso, 0.0f), 1.0f);
    const auto alfa = static_cast<unsigned char>(50.0f + 120.0f * t);
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    faixa(p, dentro, 0.06f, {255, 60, 110, 40}, fora, 0.06f, {255, 60, 110, 90});
    faixa(p, dentro, 0.07f, {255, 140, 90, alfa}, dentro + (fora - dentro) * t, 0.07f, {255, 140, 90, alfa});
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    DrawCircle3D({p.x, 0.09f, p.z}, fora, {1, 0, 0}, 90.0f, Color{255, 210, 220, 255});
    if (golpe.ataque.tipo == BossAttackType::Anel) DrawCircle3D({p.x, 0.09f, p.z}, dentro, {1, 0, 0}, 90.0f, Color{120, 255, 190, 255});
}

void drawBossImpact(const BossStrike& golpe, float forca) {
    const float dentro = golpe.ataque.tipo == BossAttackType::Anel ? golpe.ataque.raioInterno : golpe.ataque.raio * 0.85f;
    const auto alfa = static_cast<unsigned char>(220.0f * std::fmin(std::fmax(forca, 0.0f), 1.0f));
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode(BLEND_ADDITIVE);
    faixa(golpe.centro, dentro, 0.1f, {230, 120, 255, alfa}, golpe.ataque.raio, 0.1f, {230, 120, 255, alfa});
    faixa(golpe.centro, golpe.ataque.raio, 0.1f, {230, 120, 255, alfa}, golpe.ataque.raio, 2.2f, {230, 120, 255, 0});
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

} // namespace warlock::fe
