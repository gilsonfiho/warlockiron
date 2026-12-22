#pragma once

#include "combat/CombatDefs.hpp"
#include <string>
#include <vector>

#include "item/Inventory.hpp"
#include "race/Race.hpp"
#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Tela de inventário (tecla I): equipamento à esquerda, mochila em grade à
// direita, peso e créditos, e um tooltip com os detalhes do item em foco.
// Mouse: passar por cima seleciona, clique equipa/usa/desequipa.
// Teclado: setas/WASD navegam, Tab troca mochila/equipamento, Enter/E age,
// X descarta, G abre o glossário. A tela só pede ações; quem altera o inventário é o Game.
class InventoryScreen {
public:
    struct Context {
        const Inventory* inv = nullptr;
        const RaceRegistry* racas = nullptr;
        EquipContext quem;
        std::string nomeJogador;
        const CombatDefs* combate = nullptr;  // [#94] números da arma no tooltip e comparação com a equipada
    };

    struct Action {
        enum class Tipo { Nenhuma, Fechar, Usar, Equipar, Desequipar, Descartar, Glossario };
        Tipo tipo = Tipo::Nenhuma;
        int espaco = -1;                     // mochila
        EquipSlot slot = EquipSlot::Nenhum;  // equipamento
    };

    void enter();
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    // Mensagem curta no rodapé (ok = verde; senão vermelho).
    void notify(const std::string& msg, bool ok);

private:
    struct Layout {
        Rectangle painel{};
        std::vector<Rectangle> grade;
        Rectangle equip[kEquipSlots]{};
        Rectangle peso{};
        Rectangle abaGlossario{};  // [glossario]
        float s = 1.0f;
    };
    Layout layout(int capacidade) const;
    Action actionFor(const Context& c) const;
    void drawTooltip(const Fonts& fonts, const Context& c, const ItemDef& d, int qtd, Rectangle ancora,
                     bool equipado) const;

    float tempo_ = 0.0f;
    bool focoEquip_ = false;
    int sel_ = 0;       // espaço da mochila em foco
    int selEquip_ = 0;  // slot de equipamento em foco
    float aviso_ = 0.0f;
    bool avisoOk_ = true;
    std::string avisoTexto_;
    Vector2 ultimoMouse_{};
    bool mostrarTooltip_ = true;
};

// Ícone vetorial do item (arma, armadura, consumível...) dentro de `r`.
void drawItemIcon(const ItemDef& d, Rectangle r, float alpha = 1.0f);
Color rarityColor(Rarity r);

} // namespace warlock::fe::ui
