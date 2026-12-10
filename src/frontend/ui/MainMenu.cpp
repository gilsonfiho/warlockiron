#include "ui/MainMenu.hpp"

#include <cmath>

namespace warlock::fe::ui {

void drawGameTitle(const Fonts& fonts, Vector2 pos, float tam, float tempo, float alpha) {
    const std::string t1 = "WARLOCK";
    const std::string t2 = "IRON";
    const float s = uiScale();
    const Font& f = fonts.titulo;
    const float w1 = measure(f, t1, tam).x;
    const Vector2 p2{pos.x + w1 + tam * 0.06f, pos.y};

    // Falha: a cada ~5 s, por 0,15 s, o título se desloca em faixas.
    const float ciclo = std::fmod(tempo, 5.0f);
    const bool glitch = ciclo > 4.85f;
    const float pulso = 0.85f + 0.15f * std::sin(tempo * 2.2f);
    const float ab = (glitch ? 7.0f : 2.5f) * s;

    auto camada = [&](float dx, Color c1, Color c2, float a) {
        text(f, t1, Vector2{pos.x + dx, pos.y}, tam, withAlpha(c1, a * alpha));
        text(f, t2, Vector2{p2.x + dx, p2.y}, tam, withAlpha(c2, a * alpha));
    };
    // Halo largo atrás.
    glowText(f, t1, pos, tam, withAlpha(cor::Ciano, alpha), 1.4f * pulso);
    glowText(f, t2, p2, tam, withAlpha(cor::Magenta, alpha), 1.4f * pulso);
    // Aberração cromática.
    camada(-ab, cor::Ciano, cor::Ciano, 0.45f);
    camada(ab, cor::Magenta, cor::Magenta, 0.45f);
    if (glitch) {
        const int faixas = 5;
        const float h = tam / static_cast<float>(faixas);
        for (int i = 0; i < faixas; ++i) {
            const float dx = std::sin(tempo * 90.0f + static_cast<float>(i) * 2.3f) * 14.0f * s;
            BeginScissorMode(static_cast<int>(pos.x - 40 * s), static_cast<int>(pos.y + h * static_cast<float>(i)),
                             static_cast<int>(w1 * 2.2f + 80 * s), static_cast<int>(h * 0.6f));
            camada(dx, WHITE, WHITE, 0.85f);
            EndScissorMode();
        }
    }
    text(f, t1, pos, tam, withAlpha(Color{220, 252, 255, 255}, alpha));
    text(f, t2, p2, tam, withAlpha(Color{255, 214, 246, 255}, alpha));
}

MainMenu::MainMenu() {
    lista_.setItems({
        {"Novo jogo", true, "Crie seu personagem"},
        {"Continuar", false, ""},
        {"Opções", true, "Volume, mouse e tela"},
        {"Sair", true, ""},
    });
}

void MainMenu::enter(bool temSave, const std::string& infoSave) {
    tempo_ = 0.0f;
    auto& it = lista_.items();
    it[1].enabled = temSave;
    it[1].detalhe = temSave ? infoSave : "Nenhum jogo salvo";
    lista_.restart();
    if (temSave) lista_.select(1);
}

std::vector<Rectangle> MainMenu::layout() const {
    const float s = uiScale();
    const float x = 120.0f * s;
    const float y = screenH() * 0.5f - 20.0f * s;
    return lista_.column(x, y, 430.0f * s, 62.0f * s, 14.0f * s);
}

MainMenu::Action MainMenu::update(float dt, const UiSounds* sons) {
    tempo_ += dt;
    const int i = lista_.update(dt, layout(), sons);
    switch (i) {
    case 0: return Action::NovoJogo;
    case 1: return Action::Continuar;
    case 2: return Action::Opcoes;
    case 3: return Action::Sair;
    default: return Action::Nenhuma;
    }
}

void MainMenu::draw(const Fonts& fonts, const std::string& versao) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    drawVignette(0.92f);

    const float entrada = easeOutCubic(tempo_ / 0.8f);
    const float tam = 104.0f * s;
    const Vector2 pos{120.0f * s, H * 0.5f - 250.0f * s - (1.0f - entrada) * 30.0f * s};
    drawGameTitle(fonts, pos, tam, tempo_, entrada);

    // Linha neon e subtítulo.
    const float ly = pos.y + tam * 1.12f;
    const float lw = 520.0f * s * entrada;
    DrawRectangleGradientH(static_cast<int>(pos.x), static_cast<int>(ly), static_cast<int>(lw),
                           static_cast<int>(std::max(2.0f, 2.0f * s)), cor::Ciano, withAlpha(cor::Magenta, 0.0f));
    text(fonts.texto, "MAGIA E AÇO NA METRÓPOLE NEON", Vector2{pos.x, ly + 12 * s}, 24 * s,
         withAlpha(cor::TextoFraco, entrada));

    lista_.draw(fonts, layout(), cor::Ciano);

    // Rodapé: dicas de teclas e versão.
    const float fy = H - 48.0f * s;
    float x = 120.0f * s;
    x += keyHint(fonts.texto, "Setas", "navegar", Vector2{x, fy}, 20 * s) + 26 * s;
    x += keyHint(fonts.texto, "Enter", "selecionar", Vector2{x, fy}, 20 * s) + 26 * s;
    keyHint(fonts.texto, "Mouse", "clicar", Vector2{x, fy}, 20 * s);
    const Vector2 mv = measure(fonts.texto, versao, 20 * s);
    text(fonts.texto, versao, Vector2{W - mv.x - 32 * s, fy}, 20 * s, withAlpha(cor::TextoFraco, 0.8f));
}

} // namespace warlock::fe::ui
