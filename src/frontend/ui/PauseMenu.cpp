#include "ui/PauseMenu.hpp"

#include <algorithm>

namespace warlock::fe::ui {

PauseMenu::PauseMenu() {
    lista_.setItems({
        {"Continuar", true, ""},
        {"Salvar jogo", true, ""},
        {"Opções", true, ""},
        {"Menu principal", true, ""},
        {"Sair do jogo", true, ""},
    });
}

void PauseMenu::enter() {
    tempo_ = 0.0f;
    lista_.restart();
}

void PauseMenu::notifySaved(bool ok, const std::string& mensagem) {
    aviso_ = 3.5f;
    avisoOk_ = ok;
    avisoTexto_ = mensagem;
}

std::vector<Rectangle> PauseMenu::layout() const {
    const float s = uiScale();
    const float w = 400.0f * s;
    const float h = 58.0f * s;
    const float esp = 12.0f * s;
    const float total = 5.0f * h + 4.0f * esp;
    return lista_.column((screenW() - w) * 0.5f, screenH() * 0.5f - total * 0.5f + 40.0f * s, w, h, esp);
}

PauseMenu::Action PauseMenu::update(float dt, const UiSounds* sons) {
    tempo_ += dt;
    aviso_ = std::max(0.0f, aviso_ - dt);
    switch (lista_.update(dt, layout(), sons)) {
    case 0: return Action::Continuar;
    case 1: return Action::Salvar;
    case 2: return Action::Opcoes;
    case 3: return Action::MenuPrincipal;
    case 4: return Action::Sair;
    default: return Action::Nenhuma;
    }
}

void PauseMenu::draw(const Fonts& fonts, const ScreenBlur& fundo, bool ativo) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    const float a = easeOutCubic(tempo_ / 0.35f);
    fundo.draw(0.25f + 0.35f * a);
    DrawRectangleGradientV(0, 0, static_cast<int>(W), static_cast<int>(H), withAlpha(cor::Fundo, 0.35f * a),
                           withAlpha(Color{30, 0, 40, 255}, 0.45f * a));
    drawScanlines(Rectangle{0, 0, W, H}, 0.8f * a);

    const std::vector<Rectangle> rects = layout();
    if (!rects.empty()) {
        const Rectangle& r0 = rects.front();
        const Rectangle& r1 = rects.back();
        const Rectangle painel{r0.x - 40 * s, r0.y - 130 * s, r0.width + 80 * s, r1.y + r1.height - r0.y + 170 * s};
        drawPanel(painel, cor::Magenta, a);
        const float tam = 52 * s;
        textCentered(fonts.titulo, "PAUSA", W * 0.5f, painel.y + 34 * s, tam, withAlpha(cor::Magenta, 0.0f));
        const Vector2 m = measure(fonts.titulo, "PAUSA", tam);
        glowText(fonts.titulo, "PAUSA", Vector2{W * 0.5f - m.x * 0.5f, painel.y + 34 * s}, tam, withAlpha(cor::Magenta, a), 1.0f);
        textCentered(fonts.texto, "O mundo espera por você.", W * 0.5f, painel.y + 96 * s, 20 * s, withAlpha(cor::TextoFraco, a));
    }
    if (ativo) lista_.draw(fonts, rects, cor::Magenta);

    // Aviso de salvamento.
    if (aviso_ > 0.0f) {
        const float va = std::min(1.0f, aviso_ / 0.4f) * std::min(1.0f, (3.5f - aviso_) / 0.2f);
        const Color c = avisoOk_ ? cor::Ok : cor::Erro;
        const Vector2 m = measure(fonts.negrito, avisoTexto_, 24 * s);
        const Rectangle caixa{W * 0.5f - m.x * 0.5f - 24 * s, H - 120 * s - (1.0f - va) * 20 * s, m.x + 48 * s, 48 * s};
        fillChamfer(caixa, 10 * s, withAlpha(cor::Painel, 0.9f * va));
        strokeChamfer(caixa, 10 * s, 1.5f * s, withAlpha(c, va));
        text(fonts.negrito, avisoTexto_, Vector2{caixa.x + 24 * s, caixa.y + 11 * s}, 24 * s, withAlpha(c, va));
    }
    const float fy = H - 48 * s;
    float x = 48 * s;
    x += keyHint(fonts.texto, "Esc", "voltar ao jogo", Vector2{x, fy}, 19 * s) + 26 * s;
    keyHint(fonts.texto, "Enter", "selecionar", Vector2{x, fy}, 19 * s);
}

} // namespace warlock::fe::ui
