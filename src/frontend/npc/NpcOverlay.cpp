#include "npc/NpcOverlay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

#include "Assets.hpp"
#include "Convert.hpp"
#include "npc/DialogueUI.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

Color fade(Color c, float a) {
    c.a = static_cast<unsigned char>(static_cast<float>(c.a) * clampf(a, 0.0f, 1.0f));
    return c;
}

// Projeta um ponto do mundo na tela; false se estiver atrás da câmera.
bool project(const Camera3D& cam, const Vector3& p, Vector2& out) {
    const Vector3 frente = Vector3Subtract(cam.target, cam.position);
    if (Vector3DotProduct(frente, Vector3Subtract(p, cam.position)) <= 0.0f) return false;
    out = GetWorldToScreen(p, cam);
    return true;
}

Color corNome(Attitude a) {
    switch (a) {
    case Attitude::Hostil: return Color{255, 110, 120, 255};
    case Attitude::Amigavel: return Color{130, 255, 170, 255};
    default: return Color{235, 238, 250, 255};
    }
}

} // namespace

void NpcOverlay::drawNames(const Font& font, const Camera3D& cam, const World& world,
                           const NpcSystem& npcs, EntityId emFoco) const {
    // Do mais longe para o mais perto: o balão de quem está perto fica por cima.
    std::vector<std::pair<float, const NpcState*>> ordem;
    for (const NpcState& s : npcs.npcs()) {
        if (const Entity* e = world.get(s.entity)) {
            ordem.emplace_back(Vector3Distance(cam.position, toRl(e->pos)), &s);
        }
    }
    std::sort(ordem.begin(), ordem.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [dist, sp_] : ordem) {
        const NpcState& s = *sp_;
        const Entity* e = world.get(s.entity);
        if (dist > distanciaNomes) continue;
        Vector2 sp;
        if (!project(cam, toRl(e->pos + Vec3{0.0f, e->altura + 0.15f, 0.0f}), sp)) continue;

        const float a = 1.0f - clampf((dist - distanciaNomes * 0.6f) / (distanciaNomes * 0.4f), 0.0f, 1.0f);
        const float tam = clampf(30.0f - dist * 0.6f, 17.0f, 26.0f);
        const bool foco = s.entity == emFoco;

        // Nome (com sombra para ler sobre néon). [mobs] Mob ganha o selo de nível à esquerda.
        const Vector2 m = measureText(font, e->nome.c_str(), tam);
        float x = sp.x - m.x * 0.5f;
        const float y = sp.y - m.y;
        if (s.def.mob && e->nivel > 0) {
            char nv[16];
            std::snprintf(nv, sizeof(nv), "Nv %d", e->nivel);
            const float tn = tam * 0.78f;
            const Vector2 mn = measureText(font, nv, tn);
            const float bw = mn.x + 12.0f;
            x = sp.x - (bw + 6.0f + m.x) * 0.5f + bw + 6.0f;
            const Rectangle selo{x - bw - 6.0f, y + (m.y - mn.y) * 0.5f - 2.0f, bw, mn.y + 4.0f};
            DrawRectangleRounded(selo, 0.4f, 6, fade(Color{40, 10, 20, 220}, a));
            DrawRectangleRoundedLinesEx(selo, 0.4f, 6, 1.2f, fade(Color{255, 200, 60, 255}, a));
            drawText(font, nv, selo.x + 6.0f, selo.y + 2.0f, tn, fade(Color{255, 210, 90, 255}, a));
        }
        drawText(font, e->nome.c_str(), x + 1.5f, y + 1.5f, tam, fade(Color{0, 0, 0, 200}, a));
        drawText(font, e->nome.c_str(), x, y, tam, fade(foco ? Color{0, 230, 255, 255} : corNome(s.atitude), a));

        // Balão de fala
        if (s.fala.empty() || s.emDialogo) continue;
        const float fa = a * clampf(s.falaTempo / 0.4f, 0.0f, 1.0f);
        const float ft = 21.0f;
        const auto linhas = wrapText(font, s.fala, ft, 320.0f);
        float w = 0.0f;
        for (const auto& l : linhas) w = std::max(w, measureText(font, l.c_str(), ft).x);
        const float h = static_cast<float>(linhas.size()) * 25.0f + 14.0f;
        const Rectangle r{sp.x - w * 0.5f - 14.0f, y - h - 14.0f, w + 28.0f, h};
        DrawRectangleRounded(r, 0.3f, 8, fade(Color{10, 10, 28, 215}, fa));
        DrawRectangleRoundedLinesEx(r, 0.3f, 8, 1.5f, fade(corNome(s.atitude), 0.8f * fa));
        DrawTriangle(Vector2{sp.x - 8.0f, r.y + r.height}, Vector2{sp.x, r.y + r.height + 9.0f},
                     Vector2{sp.x + 8.0f, r.y + r.height}, fade(Color{10, 10, 28, 215}, fa));
        for (size_t i = 0; i < linhas.size(); ++i) {
            drawText(font, linhas[i].c_str(), r.x + 14.0f, r.y + 7.0f + static_cast<float>(i) * 25.0f, ft,
                     fade(Color{235, 240, 255, 255}, fa));
        }
    }
}

void NpcOverlay::drawPrompt(const Font& font, const Camera3D& cam, const World& world,
                            EntityId alvo) const {
    const Entity* e = world.get(alvo);
    if (!e) return;
    Vector2 sp;
    if (!project(cam, toRl(e->pos + Vec3{0.0f, e->altura * 0.55f, 0.0f}), sp)) return;
    const std::string txt = "Falar com " + e->nome;
    const float tam = 24.0f;
    const Vector2 m = measureText(font, txt.c_str(), tam);
    const float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(GetTime()) * 5.0f);
    const float bx = sp.x + 60.0f;
    const float by = sp.y - 20.0f;
    const Rectangle fundo{bx, by, m.x + 70.0f, 42.0f};
    DrawRectangleRounded(fundo, 0.5f, 8, Color{8, 10, 26, 220});
    DrawRectangleRoundedLinesEx(fundo, 0.5f, 8, 1.5f, Color{0, 230, 255, 200});
    // Tecla
    const Rectangle tecla{bx + 8.0f, by + 6.0f, 30.0f, 30.0f};
    DrawRectangleRounded(tecla, 0.25f, 6, fade(Color{255, 46, 196, 255}, pulse));
    const Vector2 em = measureText(font, "E", 22.0f);
    drawText(font, "E", tecla.x + (30.0f - em.x) * 0.5f, tecla.y + 3.0f, 22.0f, WHITE);
    drawText(font, txt.c_str(), bx + 50.0f, by + 8.0f, tam, Color{235, 240, 255, 255});
    // Linha ligando ao NPC
    DrawLineEx(Vector2{sp.x + 6.0f, sp.y}, Vector2{bx, by + 21.0f}, 1.5f, Color{0, 230, 255, 140});
    DrawCircleV(sp, 4.0f, fade(Color{0, 230, 255, 255}, pulse));
}

} // namespace warlock::fe
