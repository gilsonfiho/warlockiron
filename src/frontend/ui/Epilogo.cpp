#include "ui/Epilogo.hpp"

#include <algorithm>
#include <cstdlib>

namespace warlock::fe::ui {

void Epilogo::start(Conteudo c) {
    close();
    c_ = std::move(c);
    fase_ = Fase::Paginas;
    t_ = 0.0f;
    rolagem_ = 0.0f;
    alturaCreditos_ = 0.0f;
    if (!c_.imagem.empty() && FileExists(c_.imagem.c_str())) imagem_ = LoadTexture(c_.imagem.c_str());
    paginas_.start(c_.textos.rotulo + "  ·  " + c_.titulo, c_.paginas,
                   {c_.textos.continuar, c_.textos.creditos, c_.textos.pular});
    lista_.setItems({{c_.textos.explorar, true, c_.textos.explorarDica}, {c_.textos.menu, true, c_.textos.menuDica}});
}

void Epilogo::close() {
    fase_ = Fase::Fechado;
    paginas_.close();
    if (imagem_.id != 0) UnloadTexture(imagem_);
    imagem_ = Texture2D{};
}

void Epilogo::goTo(const std::string& onde) {
    if (onde == "creditos") {
        fase_ = Fase::Creditos;
    } else if (onde == "fim") {
        fase_ = Fase::Final;
        lista_.restart();
    } else {
        paginas_.goTo(static_cast<size_t>(std::max(0, std::atoi(onde.c_str()))));
    }
    t_ = 0.0f;
}

std::vector<Rectangle> Epilogo::botoes() const {
    const float s = uiScale();
    const float larg = 460 * s;
    return lista_.column((screenW() - larg) * 0.5f, screenH() * 0.66f, larg, 62 * s, 14 * s);
}

Epilogo::Action Epilogo::update(float dt, const UiSounds* sons) {
    if (!active()) return Action::Nenhuma;
    t_ += dt;
    switch (fase_) {
    case Fase::Paginas:
        if (paginas_.update(dt, sons)) {  // última página ou Esc
            fase_ = Fase::Creditos;
            t_ = 0.0f;
        }
        break;
    case Fase::Creditos: {
        const bool rapido = IsKeyDown(KEY_E) || IsKeyDown(KEY_SPACE) || IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        rolagem_ += dt * uiScale() * (rapido ? 320.0f : 55.0f);
        const bool acabou = alturaCreditos_ > 0.0f && rolagem_ > alturaCreditos_ + screenH() * 0.8f;
        if (acabou || (t_ > 0.4f && IsKeyPressed(KEY_ESCAPE))) {
            fase_ = Fase::Final;
            t_ = 0.0f;
            lista_.restart();
        }
        break;
    }
    case Fase::Final: {
        const int i = lista_.update(dt, botoes(), sons);
        if (t_ < 0.6f || i < 0) break;  // a tecla que pulou os créditos não escolhe nada
        close();
        return i == 0 ? Action::Explorar : Action::Menu;
    }
    case Fase::Fechado:
        break;
    }
    return Action::Nenhuma;
}

void Epilogo::draw(const Fonts& fonts) const {
    if (!active()) return;
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    if (imagem_.id != 0) {  // cobre a tela inteira, cortando o que sobrar
        const float k = std::max(W / static_cast<float>(imagem_.width), H / static_cast<float>(imagem_.height));
        const float w = static_cast<float>(imagem_.width) * k;
        const float h = static_cast<float>(imagem_.height) * k;
        DrawTextureEx(imagem_, Vector2{(W - w) * 0.5f, (H - h) * 0.5f}, 0.0f, k, WHITE);
        DrawRectangle(0, 0, static_cast<int>(W), static_cast<int>(H), withAlpha(cor::Fundo, 0.45f));
    }
    if (fase_ == Fase::Paginas) {
        paginas_.draw(fonts);
        return;
    }
    DrawRectangle(0, 0, static_cast<int>(W), static_cast<int>(H), withAlpha(cor::Fundo, 0.93f));

    if (fase_ == Fase::Creditos) {
        const float larg = std::min(W * 0.84f, 900 * s);
        const float topo = H * 0.8f - rolagem_;
        float y = topo;
        auto centrado = [&](const Font& f, const std::string& t, float tam, Color c, float passo) {
            for (const std::string& l : wrap(f, t, tam, larg)) {
                if (y > -passo && y < H) textCentered(f, l, W * 0.5f, y, tam, c);
                y += passo;
            }
        };
        for (const CreditsSection& sec : c_.creditos) {
            centrado(fonts.titulo, sec.titulo, 30 * s, cor::Ciano, 52 * s);
            for (const std::string& l : sec.linhas) {
                centrado(fonts.texto, l, 21 * s, cor::Texto, 28 * s);
                y += 8 * s;
            }
            y += 56 * s;
        }
        alturaCreditos_ = y - topo;
        const float yr = H - 46 * s;
        DrawRectangle(0, static_cast<int>(yr - 12 * s), static_cast<int>(W), static_cast<int>(H), cor::Fundo);
        float x = 40 * s;
        x += keyHint(fonts.texto, "E", c_.textos.acelerar, Vector2{x, yr}, 18 * s) + 24 * s;
        keyHint(fonts.texto, "Esc", c_.textos.pular, Vector2{x, yr}, 18 * s);
        return;
    }

    textCentered(fonts.titulo, c_.textos.fim, W * 0.5f, H * 0.10f, 72 * s, cor::Ambar);
    textCentered(fonts.negrito, c_.titulo, W * 0.5f, H * 0.10f + 90 * s, 30 * s, cor::Texto);
    const auto vistos = std::count_if(c_.finais.begin(), c_.finais.end(), [](const auto& f) { return f.second; });
    float y = H * 0.33f;
    textCentered(fonts.negrito,
                 c_.textos.vistos + "  " + std::to_string(vistos) + "/" + std::to_string(c_.finais.size()), W * 0.5f, y,
                 20 * s, cor::Ciano);
    for (const auto& [titulo, visto] : c_.finais) {
        y += 34 * s;
        textCentered(fonts.texto, visto ? titulo : c_.textos.naoVisto, W * 0.5f, y, 22 * s,
                     visto ? cor::Texto : cor::Desabilitado);
    }
    lista_.draw(fonts, botoes(), cor::Ciano);
}

} // namespace warlock::fe::ui
