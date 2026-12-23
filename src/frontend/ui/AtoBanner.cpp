#include "ui/AtoBanner.hpp"

#include <algorithm>

namespace warlock::fe::ui {

namespace {
constexpr float kDur = 6.5f;
}

void AtoBanner::show(const std::string& rotulo, const std::string& titulo, const std::string& detalhe) {
    fila_.push_back({rotulo, titulo, detalhe, 0.0f});
}

void AtoBanner::update(float dt) {
    if (fila_.empty()) return;
    fila_.front().t += dt;
    if (fila_.front().t >= kDur) fila_.pop_front();
}

void AtoBanner::draw(const Fonts& fonts) const {
    if (fila_.empty()) return;
    const Faixa& f = fila_.front();
    const float s = uiScale();
    const float W = screenW();
    const float cx = W * 0.5f;
    const float a = clamp01(std::min(f.t / 0.6f, (kDur - f.t) / 1.0f));
    const auto linhas = wrap(fonts.texto, f.detalhe, 22 * s, std::min(W * 0.8f, 900 * s));
    const float alturaTexto = static_cast<float>(linhas.size()) * 28 * s;
    const float y = screenH() * 0.4f;
    const float h = 132 * s + alturaTexto;

    DrawRectangleRec(Rectangle{0, y, W, h}, withAlpha(cor::Fundo, 0.74f * a));
    // Fios dourados que se abrem do centro.
    const float lw = W * 0.5f * clamp01(f.t / 0.9f);
    for (const float ly : {y, y + h - 2 * s}) {
        DrawRectangleRec(Rectangle{cx - lw, ly, lw * 2.0f, 2 * s}, withAlpha(cor::Ambar, 0.85f * a));
    }
    textCentered(fonts.negrito, f.rotulo, cx, y + 16 * s, 22 * s, withAlpha(cor::TextoFraco, a));
    const Vector2 m = measure(fonts.titulo, f.titulo, 54 * s);
    glowText(fonts.titulo, f.titulo, Vector2{cx - m.x * 0.5f, y + 44 * s}, 54 * s, withAlpha(cor::Ambar, a), 0.9f);
    float ly = y + 112 * s;
    for (const std::string& l : linhas) {
        textCentered(fonts.texto, l, cx, ly, 22 * s, withAlpha(cor::Texto, a));
        ly += 28 * s;
    }
}

} // namespace warlock::fe::ui
