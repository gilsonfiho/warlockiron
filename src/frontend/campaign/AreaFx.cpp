#include "campaign/AreaFx.hpp"

#include <cmath>

#include "rlgl.h"

namespace warlock::fe {

void drawArea(const AreaSite& area, bool aberta, float esbarrao, float chao, float tempo) {
    constexpr int kLados = 48;
    const Color cor{static_cast<unsigned char>(area.def->cor[0]), static_cast<unsigned char>(area.def->cor[1]),
                    static_cast<unsigned char>(area.def->cor[2]), 255};
    const float y0 = chao + 0.03f;
    const float altura = aberta ? 0.7f : 3.4f;
    const float base = aberta ? 0.30f : 0.42f + 0.4f * esbarrao;
    auto alpha = [](float a) { return static_cast<unsigned char>(std::fmin(std::fmax(a, 0.0f), 1.0f) * 255.0f); };
    auto ponto = [&](int i) {
        const float a = 2.0f * PI * static_cast<float>(i) / kLados;
        return Vector2{area.pos.x + std::cos(a) * area.raio, area.pos.z + std::sin(a) * area.raio};
    };

    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode(BLEND_ADDITIVE);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < kLados; ++i) {
        const Vector2 a = ponto(i), b = ponto(i + 1);
        const float onda = 0.8f + 0.2f * std::sin(tempo * 2.0f + static_cast<float>(i) * 0.8f);
        const unsigned char f = alpha(base * onda);
        rlColor4ub(cor.r, cor.g, cor.b, f);
        rlVertex3f(a.x, y0, a.y);
        rlVertex3f(b.x, y0, b.y);
        rlColor4ub(cor.r, cor.g, cor.b, 0);
        rlVertex3f(b.x, y0 + altura, b.y);
        rlColor4ub(cor.r, cor.g, cor.b, f);
        rlVertex3f(a.x, y0, a.y);
        rlColor4ub(cor.r, cor.g, cor.b, 0);
        rlVertex3f(b.x, y0 + altura, b.y);
        rlVertex3f(a.x, y0 + altura, a.y);
    }
    rlEnd();

    const Vector3 centro{area.pos.x, y0, area.pos.z};
    const Vector3 eixo{1, 0, 0};
    DrawCircle3D(centro, area.raio, eixo, 90.0f, Fade(cor, 0.9f));
    DrawCircle3D(centro, area.raio - 0.12f, eixo, 90.0f, Fade(cor, 0.5f));
    if (!aberta) {
        for (int k = 0; k < 3; ++k) {
            const float t = std::fmod(tempo * 0.25f + static_cast<float>(k) / 3.0f, 1.0f);
            DrawCircle3D({centro.x, y0 + t * altura, centro.z}, area.raio, eixo, 90.0f, Fade(cor, (1.0f - t) * 0.8f));
        }
    }
    // Marco: coluna de luz e um losango girando.
    DrawCylinderEx(centro, {centro.x, y0 + 3.0f, centro.z}, 0.42f, 0.12f, 16, Fade(cor, 0.35f));
    DrawCylinderEx(centro, {centro.x, y0 + 0.25f, centro.z}, 0.75f, 0.6f, 16, Fade(cor, 0.45f));
    const float my = y0 + 1.6f + 0.08f * std::sin(tempo * 1.8f);
    const Vector3 topo{centro.x, my + 0.5f, centro.z}, fundo{centro.x, my - 0.5f, centro.z};
    for (int i = 0; i < 4; ++i) {
        const float a = tempo + static_cast<float>(i) * PI * 0.5f;
        const float b = a + PI * 0.5f;
        const Vector3 p{centro.x + std::cos(a) * 0.32f, my, centro.z + std::sin(a) * 0.32f};
        const Vector3 q{centro.x + std::cos(b) * 0.32f, my, centro.z + std::sin(b) * 0.32f};
        DrawTriangle3D(topo, p, q, Fade(cor, 0.5f));
        DrawTriangle3D(fundo, p, q, Fade(cor, 0.5f));
        DrawLine3D(topo, p, WHITE);
        DrawLine3D(fundo, p, WHITE);
        DrawLine3D(p, q, WHITE);
    }
    rlDrawRenderBatchActive();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

} // namespace warlock::fe
