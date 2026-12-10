#include "ui/OptionsMenu.hpp"

#include <cmath>
#include <cstdio>

namespace warlock::fe::ui {
namespace {
const char* kRotulos[] = {"Volume geral", "Sensibilidade do mouse", "Tela cheia", "Mostrar FPS (F3)", "Voltar"};
float sensToFrac(float v) { return (v - GameSettings::kSensMin) / (GameSettings::kSensMax - GameSettings::kSensMin); }
float fracToSens(float f) { return GameSettings::kSensMin + f * (GameSettings::kSensMax - GameSettings::kSensMin); }
} // namespace

void OptionsMenu::enter(const GameSettings& atual) {
    s_ = atual;
    sel_ = 0;
    tempo_ = 0.0f;
    for (float& h : hover_) h = 0.0f;
    arrastando_[0] = arrastando_[1] = false;
    lastMouse_ = GetMousePosition();
}

OptionsMenu::Layout OptionsMenu::layout() const {
    const float s = uiScale();
    Layout l;
    const float w = 780.0f * s;
    const float h = 560.0f * s;
    l.painel = Rectangle{(screenW() - w) * 0.5f, (screenH() - h) * 0.5f, w, h};
    const float y0 = l.painel.y + 120.0f * s;
    for (int i = 0; i < kLinhas; ++i) {
        const float y = y0 + static_cast<float>(i) * 72.0f * s + (i == kLinhas - 1 ? 18.0f * s : 0.0f);
        l.linhas[i] = Rectangle{l.painel.x + 40 * s, y, w - 80 * s, 58 * s};
        l.controles[i] = Rectangle{l.painel.x + w * 0.52f, y + 22 * s, w * 0.48f - 110 * s, 14 * s};
    }
    l.linhas[kLinhas - 1].width = 260 * s;
    l.linhas[kLinhas - 1].x = l.painel.x + (w - 260 * s) * 0.5f;
    return l;
}

OptionsMenu::Result OptionsMenu::update(float dt, const UiSounds* sons) {
    tempo_ += dt;
    Result r = Result::Nada;
    const Layout l = layout();
    const GameSettings antes = s_;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || IsKeyPressed(KEY_TAB)) {
        sel_ = (sel_ + 1) % kLinhas;
        if (sons) sons->hover();
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        sel_ = (sel_ + kLinhas - 1) % kLinhas;
        if (sons) sons->hover();
    }
    int dir = 0;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT) || IsKeyPressed(KEY_D)) dir = 1;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT) || IsKeyPressed(KEY_A)) dir = -1;
    const bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);

    // Mouse: passar por cima seleciona; clique ativa.
    const Vector2 m = GetMousePosition();
    const bool moveu = std::fabs(m.x - lastMouse_.x) + std::fabs(m.y - lastMouse_.y) > 0.5f;
    lastMouse_ = m;
    bool clique = false;
    for (int i = 0; i < kLinhas; ++i) {
        if (CheckCollisionPointRec(m, l.linhas[i])) {
            if (moveu && sel_ != i) {
                sel_ = i;
                if (sons) sons->hover();
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                sel_ = i;
                clique = true;
            }
        }
    }

    // Sliders (teclado e arraste).
    if (sel_ == 0 && dir != 0) s_.volume += 0.05f * static_cast<float>(dir);
    if (sel_ == 1 && dir != 0) s_.sensibilidade += 0.1f * static_cast<float>(dir);
    s_.clamp();
    s_.volume = sliderInput(l.controles[0], s_.volume, &arrastando_[0]);
    s_.sensibilidade = fracToSens(sliderInput(l.controles[1], sensToFrac(s_.sensibilidade), &arrastando_[1]));
    // Toggles.
    if ((enter || clique || dir != 0) && sel_ == 2) s_.telaCheia = !s_.telaCheia;
    if ((enter || clique || dir != 0) && sel_ == 3) s_.mostrarFps = !s_.mostrarFps;
    if ((enter || clique) && sel_ == 4) {
        if (sons) sons->back();
        r = Result::Fechar;
    }
    s_.clamp();

    for (int i = 0; i < kLinhas; ++i) hover_[i] = approach(hover_[i], i == sel_ ? 1.0f : 0.0f, 14.0f, dt);

    const bool mudou = std::fabs(antes.volume - s_.volume) > 1e-4f ||
                       std::fabs(antes.sensibilidade - s_.sensibilidade) > 1e-4f ||
                       antes.telaCheia != s_.telaCheia || antes.mostrarFps != s_.mostrarFps;
    if (mudou && r == Result::Nada) {
        if (sons && (antes.telaCheia != s_.telaCheia || antes.mostrarFps != s_.mostrarFps)) sons->confirm();
        r = Result::Alterou;
    }
    return r;
}

void OptionsMenu::draw(const Fonts& fonts) const {
    const float s = uiScale();
    const Layout l = layout();
    const float a = easeOutCubic(tempo_ / 0.3f);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(cor::Fundo, 0.55f * a));

    Rectangle painel = l.painel;
    painel.y += (1.0f - a) * 24.0f * s;
    drawPanel(painel, cor::Ciano, a);
    glowText(fonts.titulo, "OPÇÕES", Vector2{painel.x + 40 * s, painel.y + 34 * s}, 40 * s, withAlpha(cor::Ciano, a), 0.8f);
    text(fonts.texto, "As mudanças valem na hora e ficam salvas.", Vector2{painel.x + 40 * s, painel.y + 82 * s},
         20 * s, withAlpha(cor::TextoFraco, a));

    char buf[32];
    for (int i = 0; i < kLinhas; ++i) {
        const Rectangle r = l.linhas[i];
        const float h = hover_[i];
        if (i == kLinhas - 1) {
            drawButton(fonts, r, kRotulos[i], h, true, cor::Ciano, a);
            continue;
        }
        if (h > 0.01f) {
            DrawRectangleRec(r, withAlpha(cor::Ciano, 0.07f * h * a));
            DrawRectangleRec(Rectangle{r.x, r.y, 3 * s, r.height}, withAlpha(cor::Magenta, h * a));
        }
        DrawRectangleRec(Rectangle{r.x, r.y + r.height, r.width, 1}, withAlpha(cor::Ciano, 0.15f * a));
        text(fonts.negrito, kRotulos[i], Vector2{r.x + 18 * s + 6 * s * h, r.y + 14 * s}, 26 * s,
             withAlpha(lerpColor(cor::Texto, brighten(cor::Ciano, 0.5f), h), a));

        const Rectangle c = l.controles[i];
        if (i <= 1) {
            const float frac = i == 0 ? s_.volume : sensToFrac(s_.sensibilidade);
            drawSlider(c, frac, sel_ == i, cor::Ciano, a);
            if (i == 0) std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::lround(s_.volume * 100.0f)));
            else std::snprintf(buf, sizeof(buf), "%.1fx", static_cast<double>(s_.sensibilidade));
            text(fonts.negrito, buf, Vector2{c.x + c.width + 18 * s, r.y + 14 * s}, 24 * s, withAlpha(cor::Texto, a));
        } else {
            const bool on = i == 2 ? s_.telaCheia : s_.mostrarFps;
            const Rectangle pill{c.x, r.y + 14 * s, 70 * s, 30 * s};
            DrawRectangleRounded(pill, 1.0f, 12, withAlpha(on ? cor::Ciano : Color{30, 34, 64, 255}, (on ? 0.35f : 0.9f) * a));
            DrawRectangleRoundedLinesEx(pill, 1.0f, 12, 1.5f * s, withAlpha(on ? cor::Ciano : cor::TextoFraco, a));
            const float kx = on ? pill.x + pill.width - 15 * s : pill.x + 15 * s;
            DrawCircleV(Vector2{kx, pill.y + pill.height * 0.5f}, 10 * s, withAlpha(on ? brighten(cor::Ciano, 0.5f) : cor::TextoFraco, a));
            text(fonts.negrito, on ? "Ligado" : "Desligado", Vector2{pill.x + pill.width + 18 * s, r.y + 14 * s}, 24 * s,
                 withAlpha(on ? cor::Texto : cor::TextoFraco, a));
        }
    }
    const float fy = painel.y + painel.height - 40 * s;
    float x = painel.x + 40 * s;
    x += keyHint(fonts.texto, "Setas", "ajustar", Vector2{x, fy}, 18 * s) + 22 * s;
    keyHint(fonts.texto, "Esc", "voltar", Vector2{x, fy}, 18 * s);
}

} // namespace warlock::fe::ui
