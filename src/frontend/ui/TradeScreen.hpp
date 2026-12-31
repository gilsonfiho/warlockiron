#pragma once

#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "combat/CombatDefs.hpp"
#include "item/Shop.hpp"
#include "raylib.h"
#include "ui/ItemIcons.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// [comercio] Tela do baú e da loja: mochila à esquerda; baú ou estoque do vendedor à direita.
// Clique (ou Enter/E) passa 1 unidade para o outro lado (guardar/retirar, vender/comprar); Shift passa a
// pilha (na compra, 5). Na troca (#181), marca-se a arma da mochila que sai e depois a que se quer; um segundo
// clique confirma. Setas/WASD navegam, Tab troca de lado, I ou Esc fecham.
class TradeScreen {
public:
    enum class Modo { Bau, Loja, Troca };

    struct Context {
        const Inventory* mochila = nullptr;
        const Inventory* bau = nullptr;
        const ShopDef* loja = nullptr;
        EquipContext quem;                     // requisitos e raça das miniaturas
        const CombatDefs* combate = nullptr;   // números da arma
        const AbilityDatabase* habilidades = nullptr;
        ItemIcons* icons = nullptr;
    };

    struct Action {
        enum class Tipo { Nenhuma, Fechar, Guardar, Retirar, Vender, Comprar, Trocar };
        Tipo tipo = Tipo::Nenhuma;
        int espaco = -1;  // Guardar/Vender/Trocar: mochila; Retirar: baú
        std::string id;   // Comprar e Trocar (o que se recebe)
        int qtd = 1;
    };

    void enter(Modo m);
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    void notify(const std::string& msg, bool ok);
    void clearOffer() { oferta_ = -1; }  // a troca foi feita

private:
    static constexpr int kColunas = 6;
    struct Layout {
        Rectangle painel{};
        std::vector<Rectangle> lado[2];  // 0 = mochila, 1 = baú/loja
        Rectangle detalhe{};
        float s = 1.0f;
    };
    Layout layout(const Context& c) const;
    int quantos(const Context& c, int lado) const;
    // Item na célula (nullptr = vazia) e quantidade.
    const ItemDef* itemEm(const Context& c, int lado, int i, int* qtd) const;
    Action acao(const Context& c, bool tudo);
    Action acaoTroca(const Context& c);
    // Troca: a arma oferecida (nullptr = nenhuma).
    const ItemDef* oferta(const Context& c) const { return modo_ == Modo::Troca ? itemEm(c, 0, oferta_, nullptr) : nullptr; }
    std::string textoPreco(const Context& c, const ItemDef& d) const;

    Modo modo_ = Modo::Bau;
    int foco_ = 0;
    int sel_ = 0;
    float aviso_ = 0.0f;
    bool avisoOk_ = true;
    std::string avisoTexto_;
    int confirmar_ = -1;  // espaço de item raro (venda) ou da arma desejada (troca) esperando o segundo clique
    int oferta_ = -1;     // troca: espaço da mochila com a arma que sai
    Vector2 ultimoMouse_{};
};

} // namespace warlock::fe::ui
