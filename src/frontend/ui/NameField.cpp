#include "ui/NameField.hpp"

#include <cmath>

#include "core/Utf8.hpp"
#include "player/PlayerName.hpp"

namespace warlock::fe::ui {

void NameField::reset(const std::string& inicial) {
    texto_ = inicial;
    selecionado_ = true;
    tempo_ = 0.0f;
    erroPulso_ = 0.0f;
}

bool NameField::update(float dt, const UiSounds* sons) {
    tempo_ += dt;
    erroPulso_ = approach(erroPulso_, 0.0f, 8.0f, dt);
    bool mudou = false;
    for (int cp = GetCharPressed(); cp > 0; cp = GetCharPressed()) {
        if (selecionado_ && isNameCodepointAllowed(static_cast<uint32_t>(cp)) && cp != ' ') {
            texto_.clear();
            selecionado_ = false;
        }
        if (appendNameCodepoint(texto_, static_cast<uint32_t>(cp))) {
            mudou = true;
            if (sons) sons->type();
        } else {
            erroPulso_ = 1.0f;
        }
        tempo_ = 0.0f;  // cursor aceso enquanto digita
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
        if (selecionado_ || IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
            texto_.clear();
        } else {
            utf8PopBack(texto_);
        }
        selecionado_ = false;
        mudou = true;
        tempo_ = 0.0f;
        if (sons) sons->type();
    }
    return mudou;
}

void NameField::draw(const Fonts& fonts, Rectangle r, bool valido) const {
    const float s = uiScale();
    const float tremida = std::sin(tempo_ * 60.0f) * 5.0f * s * erroPulso_;
    r.x += tremida;
    const Color borda = valido ? cor::Ciano : cor::Erro;
    fillChamfer(r, 10 * s, withAlpha(Color{4, 6, 16, 255}, 0.9f));
    fillChamfer(Rectangle{r.x, r.y + r.height - 3 * s, r.width, 3 * s}, 0, withAlpha(borda, 0.8f));
    strokeChamfer(r, 10 * s, std::max(1.0f, 1.4f * s), withAlpha(borda, 0.7f));

    const float tam = r.height * 0.52f;
    const float x = r.x + 16 * s;
    const float y = r.y + (r.height - tam) * 0.5f;
    const Vector2 m = measure(fonts.negrito, texto_, tam);
    if (selecionado_ && !texto_.empty()) {
        DrawRectangleRec(Rectangle{x - 3 * s, y - 2 * s, m.x + 6 * s, tam + 4 * s}, withAlpha(cor::Ciano, 0.25f));
    }
    text(fonts.negrito, texto_, Vector2{x, y}, tam, cor::Texto);
    // Cursor piscando (suave, não liga/desliga seco).
    const float blink = 0.5f + 0.5f * std::cos(tempo_ * 5.5f);
    DrawRectangleRec(Rectangle{x + m.x + 3 * s, y, 2.5f * s, tam}, withAlpha(cor::Magenta, 0.25f + 0.75f * blink));

    const std::string contador = std::to_string(utf8Length(texto_)) + "/" + std::to_string(kNomeMaxLetras);
    const float tc = r.height * 0.30f;
    const Vector2 mc = measure(fonts.texto, contador, tc);
    text(fonts.texto, contador, Vector2{r.x + r.width - mc.x - 14 * s, r.y + (r.height - tc) * 0.5f}, tc,
         cor::TextoFraco);
}

} // namespace warlock::fe::ui
