#pragma once

#include <string>

#include "glossary/Glossary.hpp"
#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// [glossario] Aba "Glossário" do inventário (tecla G): bestiário e catálogo de
// itens. Lista à esquerda com contador de descobertas, detalhes à direita.
// Teclado: Tab troca Mobs/Itens, setas/WASD navegam, F (ou clique na caixa)
// busca por nome, G volta ao inventário, I fecha. A tela só lê o Glossary.
class GlossaryScreen {
public:
    struct Context {
        const Glossary* glossario = nullptr;
        const GameData* data = nullptr;
    };

    struct Action {
        enum class Tipo { Nenhuma, Fechar, Inventario };
        Tipo tipo = Tipo::Nenhuma;
    };

    void enter();
    // Abre numa categoria com uma entrada em foco (depuração e atalhos).
    void select(GlossaryCategory cat, int sel) { cat_ = cat; sel_ = sel; topo_ = 0; }
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    // Digitando na busca: o Esc só sai da busca.
    bool typing() const { return digitando_; }
    void stopTyping() { digitando_ = false; }

private:
    struct Layout {
        Rectangle painel{};
        Rectangle abaInventario{}, abaGlossario{};
        Rectangle abaMobs{}, abaItens{}, abaCronicas{};
        Rectangle busca{};
        Rectangle lista{};
        Rectangle detalhe{};
        float linha = 0.0f;
        float s = 1.0f;
    };
    Layout layout() const;
    int visibleRows(const Layout& l) const;

    float tempo_ = 0.0f;
    GlossaryCategory cat_ = GlossaryCategory::Mobs;
    int sel_ = 0;
    int topo_ = 0;  // primeira linha visível
    std::string busca_;
    bool digitando_ = false;
    Vector2 ultimoMouse_{};
};

} // namespace warlock::fe::ui
