#include "ui/Minimap.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace warlock::fe::ui {

void drawRoute(const std::vector<Vector2>& pontos, float espessura) {
    for (const auto& [largura, c] : {std::pair<float, Color>{espessura * 2.0f, withAlpha(BLACK, 0.75f)}, {espessura, cor::Rota}}) {
        for (size_t i = 1; i < pontos.size(); ++i) {
            DrawLineEx(pontos[i - 1], pontos[i], largura, c);
            DrawCircleV(pontos[i], largura * 0.5f, c);  // fecha as quinas
        }
    }
}

// Gota invertida com a ponta exatamente no lugar marcado.
void drawPin(Vector2 p, float r, Color c) {
    const Vector2 topo{p.x, p.y - r * 2.1f};
    for (const auto& [f, cor] : {std::pair<float, Color>{1.35f, withAlpha(BLACK, 0.75f)}, {1.0f, c}}) {
        DrawCircleV(topo, r * f, cor);
        drawTri(Vector2{topo.x - r * f * 0.92f, topo.y + r * f * 0.4f}, Vector2{p.x, p.y + (f - 1.0f) * r},
                Vector2{topo.x + r * f * 0.92f, topo.y + r * f * 0.4f}, cor);
    }
    DrawCircleV(topo, r * 0.4f, withAlpha(BLACK, 0.8f));
}

void Minimap::draw(const Fonts& fonts, Rectangle area, float px, float pz, float playerYaw, float cameraYaw,
                   const std::vector<Dot>& pontos, const char* rotulo, Color corRotulo, float tempo) const {
    const float s = uiScale();
    const Vector2 c{area.x + area.width * 0.5f, area.y + area.height * 0.5f};
    const float escala = area.width * 0.5f / alcance;
    // Eixos da câmera no plano XZ: frente = (sin, cos); direita da tela = (-cos, sin).
    const float fx = std::sin(cameraYaw);
    const float fz = std::cos(cameraYaw);
    auto toScreen = [&](float x, float z) {
        const float dx = x - px;
        const float dz = z - pz;
        const float frente = dx * fx + dz * fz;
        const float direita = -dx * fz + dz * fx;
        return Vector2{c.x + direita * escala, c.y - frente * escala};
    };

    fillChamfer(area, 14 * s, withAlpha(Color{4, 6, 16, 255}, 0.82f));
    BeginScissorMode(static_cast<int>(area.x), static_cast<int>(area.y), static_cast<int>(area.width),
                     static_cast<int>(area.height));
    const float raioVisivel = alcance * 1.5f;
    for (const Shape& f : formas_) {
        if (f.x1 < px - raioVisivel || f.x0 > px + raioVisivel || f.z1 < pz - raioVisivel || f.z0 > pz + raioVisivel) continue;
        const Vector2 q[4] = {toScreen(f.x0, f.z0), toScreen(f.x1, f.z0), toScreen(f.x1, f.z1), toScreen(f.x0, f.z1)};
        fillConvex(q, 4, f.cor);
    }
    if (rota.size() > 1) {  // [rota]
        std::vector<Vector2> tela;
        tela.reserve(rota.size());
        for (const Vector2& v : rota) tela.push_back(toScreen(v.x, v.y));
        drawRoute(tela, 3.0f * s);
    }
    // Anéis de distância e varredura de radar.
    DrawCircleLinesV(c, area.width * 0.25f, withAlpha(cor::Ciano, 0.12f));
    DrawCircleLinesV(c, area.width * 0.45f, withAlpha(cor::Ciano, 0.10f));
    const float ang = std::fmod(tempo * 1.4f, 2.0f * PI);
    for (int i = 0; i < 12; ++i) {
        const float a0 = ang - static_cast<float>(i) * 0.05f;
        const float r = area.width * 0.7f;
        drawTri(c, Vector2{c.x + std::cos(a0) * r, c.y + std::sin(a0) * r},
                Vector2{c.x + std::cos(a0 - 0.05f) * r, c.y + std::sin(a0 - 0.05f) * r},
                withAlpha(cor::Ciano, 0.05f * (1.0f - static_cast<float>(i) / 12.0f)));
    }
    for (const Dot& d : pontos) {
        Vector2 p = toScreen(d.x, d.z);
        if (d.objetivo) {
            const float margem = 12.0f * s;
            const float maior = std::max(std::fabs(p.x - c.x), std::fabs(p.y - c.y));
            const float limite = area.width * 0.5f - margem;
            if (maior > limite) {
                p.x = c.x + (p.x - c.x) * limite / maior;
                p.y = c.y + (p.y - c.y) * limite / maior;
            }
            const float r = (5.0f + 0.8f * std::sin(tempo * 4.0f)) * s * d.raio;
            for (const auto& [raio, cor] : {std::pair<float, Color>{r + 2.0f * s, withAlpha(BLACK, 0.7f)}, {r, d.cor}}) {
                const Vector2 pts[4] = {{p.x, p.y - raio}, {p.x + raio, p.y}, {p.x, p.y + raio}, {p.x - raio, p.y}};
                fillConvex(pts, 4, cor);
            }
            continue;
        }
        if (d.destino) {  // [rota] preso à borda quando está longe
            const float limite = area.width * 0.5f - 16.0f * s;
            const float maior = std::max(std::fabs(p.x - c.x), std::fabs(p.y - c.y));
            if (maior > limite) {
                p.x = c.x + (p.x - c.x) * limite / maior;
                p.y = c.y + (p.y - c.y) * limite / maior;
            }
            drawPin(Vector2{p.x, p.y + 6.0f * s}, 4.5f * s * d.raio, d.cor);
            continue;
        }
        if (d.portal) {  // [portais] anel colorido com ponto no centro
            DrawCircleV(p, 6.2f * s * d.raio, withAlpha(BLACK, 0.6f));
            DrawRing(p, 3.6f * s * d.raio, 5.2f * s * d.raio, 0.0f, 360.0f, 24, d.cor);
            DrawCircleV(p, 1.6f * s * d.raio, d.cor);
            continue;
        }
        if (d.porta) {  // [interiores]
            const float r = 4.0f * s * d.raio;
            DrawRectangleRec(Rectangle{p.x - r - s, p.y - r - s, 2 * (r + s), 2 * (r + s)}, withAlpha(BLACK, 0.7f));
            DrawRectangleRec(Rectangle{p.x - r, p.y - r, 2 * r, 2 * r}, d.cor);
            DrawRectangleRec(Rectangle{p.x - r * 0.35f, p.y - r * 0.3f, r * 0.7f, r * 1.3f}, withAlpha(BLACK, 0.8f));
            continue;
        }
        DrawCircleV(p, 3.2f * s * d.raio, withAlpha(BLACK, 0.6f));
        DrawCircleV(p, 2.4f * s * d.raio, d.cor);
    }
    EndScissorMode();

    // Seta do jogador (relativa à câmera).
    const float rel = playerYaw - cameraYaw;
    const float dirX = -std::sin(rel);  // direita da tela
    const float dirY = -std::cos(rel);  // para cima
    const float L = 11.0f * s;
    const Vector2 ponta{c.x + dirX * L, c.y + dirY * L};
    const Vector2 lado{-dirY, dirX};
    const Vector2 a{c.x - dirX * L * 0.6f + lado.x * L * 0.7f, c.y - dirY * L * 0.6f + lado.y * L * 0.7f};
    const Vector2 b{c.x - dirX * L * 0.6f - lado.x * L * 0.7f, c.y - dirY * L * 0.6f - lado.y * L * 0.7f};
    const Vector2 meio{c.x - dirX * L * 0.2f, c.y - dirY * L * 0.2f};
    DrawCircleV(c, 14 * s, withAlpha(cor::Ciano, 0.18f));
    drawTri(ponta, a, meio, WHITE);
    drawTri(ponta, meio, b, brighten(cor::Ciano, 0.5f));

    strokeChamfer(area, 14 * s, std::max(1.0f, 1.6f * s), withAlpha(cor::Ciano, 0.75f));
    // Marcador "N" (norte = +Z) girando na borda.
    const Vector2 n = toScreen(px, pz + alcance * 0.86f);
    const float nx = std::fmax(area.x + 10 * s, std::fmin(area.x + area.width - 10 * s, n.x));
    const float ny = std::fmax(area.y + 10 * s, std::fmin(area.y + area.height - 10 * s, n.y));
    DrawCircleV(Vector2{nx, ny}, 10 * s, withAlpha(cor::Painel, 0.9f));
    textCentered(fonts.negrito, "N", nx, ny - 9 * s, 18 * s, cor::Magenta);
    if (rotulo && *rotulo) {
        const float t = 18 * s;
        const Vector2 m = measure(fonts.negrito, rotulo, t);
        const Rectangle tag{area.x + area.width - m.x - 22 * s, area.y + area.height + 6 * s, m.x + 22 * s, t + 10 * s};
        fillChamfer(tag, 6 * s, withAlpha(cor::Painel, 0.85f));
        DrawRectangleRec(Rectangle{tag.x, tag.y, 3 * s, tag.height}, corRotulo);
        text(fonts.negrito, rotulo, Vector2{tag.x + 13 * s, tag.y + 5 * s}, t, corRotulo);
    }
}

} // namespace warlock::fe::ui
