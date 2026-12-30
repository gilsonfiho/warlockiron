#include "ui/MainMenu.hpp"

#include <algorithm>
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

MainMenu::MainMenu() { mostrarPrincipal(); }

void MainMenu::enter(std::vector<PersonagemSalvo> saves, bool corrompido,
                     std::vector<std::pair<std::string, bool>> finais, const EndingTexts& textos) {
    saves_ = std::move(saves);
    corrompido_ = corrompido;
    escolhido_ = 0;
    finais_ = std::move(finais);
    rotuloFinais_ = textos.vistos;
    naoVisto_ = textos.naoVisto;
    tempo_ = 0.0f;
    mostrarPrincipal();
}

void MainMenu::mostrarPrincipal() {
    escolhendo_ = false;
    const bool temSave = !saves_.empty();
    std::string continuar = corrompido_ ? "Save corrompido" : "Nenhum jogo salvo";
    if (saves_.size() == 1) continuar = saves_[0].titulo + "  ·  " + saves_[0].detalhe;
    if (saves_.size() > 1) continuar = "Escolher entre " + std::to_string(saves_.size()) + " personagens";
    lista_.setItems({
        {"Novo jogo", true, temSave ? "Os personagens salvos continuam guardados" : "Crie seu personagem"},
        {"Continuar", temSave, continuar},
        {"Opções", true, "Volume, mouse e tela"},
        {"Sair", true, ""},
    });
    if (temSave) lista_.select(1);
}

// Até quatro personagens por página; com mais, três e um item para ver os outros.
void MainMenu::mostrarPersonagens(size_t primeiro) {
    escolhendo_ = true;
    primeiro_ = primeiro < saves_.size() ? primeiro : 0;
    const size_t porPagina = saves_.size() > 4 ? 3 : 4;
    naPagina_ = std::min(porPagina, saves_.size() - primeiro_);
    std::vector<MenuList::Item> itens;
    for (size_t i = primeiro_; i < primeiro_ + naPagina_; ++i) itens.push_back({saves_[i].titulo, true, saves_[i].detalhe});
    if (saves_.size() > 4) itens.push_back({"Outros personagens", true, ""});
    itens.push_back({"Voltar", true, ""});
    lista_.setItems(std::move(itens));
}

std::vector<Rectangle> MainMenu::layout() const {
    const float s = uiScale();
    const float x = 120.0f * s;
    const float y = screenH() * 0.5f - 20.0f * s;
    return lista_.column(x, y, 430.0f * s, 62.0f * s, 14.0f * s);
}

MainMenu::Action MainMenu::update(float dt, const UiSounds* sons) {
    tempo_ += dt;
    if (escolhendo_ && IsKeyPressed(KEY_ESCAPE)) {
        if (sons) sons->back();
        mostrarPrincipal();
        return Action::Nenhuma;
    }
    const int i = lista_.update(dt, layout(), sons);
    if (escolhendo_) {
        if (i < 0) return Action::Nenhuma;
        const size_t item = static_cast<size_t>(i);
        if (item < naPagina_) {
            escolhido_ = primeiro_ + item;
            return Action::Continuar;
        }
        if (saves_.size() > 4 && item == naPagina_) mostrarPersonagens(primeiro_ + naPagina_);
        else mostrarPrincipal();
        return Action::Nenhuma;
    }
    switch (i) {
    case 0: return Action::NovoJogo;
    case 1:
        if (saves_.size() > 1) {
            mostrarPersonagens(0);
            return Action::Nenhuma;
        }
        escolhido_ = 0;
        return Action::Continuar;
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

    // [finais] painel com os finais já vistos (só depois do primeiro).
    const auto vistos = std::count_if(finais_.begin(), finais_.end(), [](const auto& f) { return f.second; });
    if (vistos > 0) {
        const float larg = 340 * s;
        const float alt = (64 + 32 * static_cast<float>(finais_.size())) * s;
        const Rectangle r{W - larg - 40 * s, H - alt - 90 * s, larg, alt};
        drawPanel(r, cor::Ambar, 0.9f * entrada, 12 * s);
        text(fonts.negrito, rotuloFinais_ + "  " + std::to_string(vistos) + "/" + std::to_string(finais_.size()),
             Vector2{r.x + 22 * s, r.y + 16 * s}, 20 * s, withAlpha(cor::Ambar, entrada));
        float y = r.y + 50 * s;
        for (const auto& [titulo, visto] : finais_) {
            text(fonts.texto, visto ? titulo : naoVisto_, Vector2{r.x + 22 * s, y}, 21 * s,
                 withAlpha(visto ? cor::Texto : cor::Desabilitado, entrada));
            y += 32 * s;
        }
    }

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
