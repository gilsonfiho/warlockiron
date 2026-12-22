#include "ui/RiftHud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace warlock::fe::ui {

void RiftHud::draw(const Fonts& fonts, const Info& in, float tempo) const {
    const float s = uiScale();
    const float cx = screenW() * 0.5f;

    // Faixa grande: entra rápido, fica e some.
    constexpr float kDur = 5.0f;
    if (in.faixaT >= 0.0f && in.faixaT < kDur) {
        const float a = std::clamp(std::min(in.faixaT / 0.3f, (kDur - in.faixaT) / 0.8f), 0.0f, 1.0f);
        const float y = screenH() * 0.27f;
        const Rectangle faixa{0.0f, y - 14.0f * s, screenW(), 120.0f * s};
        DrawRectangleRec(faixa, withAlpha(Color{6, 4, 16, 255}, 0.62f * a));
        DrawRectangle(0, static_cast<int>(faixa.y), static_cast<int>(faixa.width), static_cast<int>(2.0f * s),
                      withAlpha(in.faixaCor, 0.9f * a));
        DrawRectangle(0, static_cast<int>(faixa.y + faixa.height), static_cast<int>(faixa.width), static_cast<int>(2.0f * s),
                      withAlpha(in.faixaCor, 0.9f * a));
        glowText(fonts.titulo, in.faixaTitulo,
                 {cx - measure(fonts.titulo, in.faixaTitulo, 44.0f * s).x * 0.5f, y}, 44.0f * s, in.faixaCor, a);
        textCentered(fonts.texto, in.faixaDetalhe, cx, y + 62.0f * s, 22.0f * s, withAlpha(Color{225, 220, 245, 255}, a));
    }
    if (!in.ativa) return;

    // Painel no alto, abaixo do centro do HUD.
    const float w = 360.0f * s;
    const float h = 82.0f * s;
    const Rectangle r{cx - w * 0.5f, 18.0f * s, w, h};
    const float pulso = 0.75f + 0.25f * std::sin(tempo * 5.0f);
    drawPanel(r, withAlpha(in.cor, pulso), 0.9f, 12.0f * s);
    text(fonts.titulo, in.titulo, {r.x + 16.0f * s, r.y + 8.0f * s}, 22.0f * s, in.cor);
    text(fonts.texto, in.nome, {r.x + 16.0f * s, r.y + 34.0f * s}, 18.0f * s, Color{235, 230, 250, 255});
    const std::string dir = in.restantes + (in.guardiao.empty() ? std::string() : "  ·  " + in.guardiao);
    text(fonts.texto, dir, {r.x + 16.0f * s, r.y + 56.0f * s}, 17.0f * s, Color{200, 195, 225, 255});
    const Vector2 t = measure(fonts.texto, in.tempo, 20.0f * s);
    text(fonts.texto, in.tempo, {r.x + r.width - t.x - 16.0f * s, r.y + 10.0f * s}, 20.0f * s, Color{255, 220, 150, 255});
    // Barra do tempo restante.
    const Rectangle barra{r.x + 16.0f * s, r.y + r.height - 8.0f * s, r.width - 32.0f * s, 3.0f * s};
    DrawRectangleRec(barra, withAlpha(in.cor, 0.25f));
    DrawRectangle(static_cast<int>(barra.x), static_cast<int>(barra.y),
                  static_cast<int>(barra.width * std::clamp(in.fracaoTempo, 0.0f, 1.0f)), static_cast<int>(barra.height), in.cor);
    // Seta apontando para o portal (relativa à câmera) e a distância.
    const Vector2 c{r.x + r.width + 34.0f * s, r.y + r.height * 0.5f};
    const float a = in.anguloRel;
    const Vector2 ponta{c.x + std::sin(a) * 18.0f * s, c.y - std::cos(a) * 18.0f * s};
    const Vector2 e1{c.x + std::sin(a + 2.5f) * 12.0f * s, c.y - std::cos(a + 2.5f) * 12.0f * s};
    const Vector2 e2{c.x + std::sin(a - 2.5f) * 12.0f * s, c.y - std::cos(a - 2.5f) * 12.0f * s};
    drawTri(ponta, e1, e2, withAlpha(in.cor, 0.95f));
    char buf[24];
    std::snprintf(buf, sizeof buf, "%d m", static_cast<int>(in.distancia));
    textCentered(fonts.texto, buf, c.x, c.y + 20.0f * s, 15.0f * s, Color{215, 210, 235, 255});
}

} // namespace warlock::fe::ui
