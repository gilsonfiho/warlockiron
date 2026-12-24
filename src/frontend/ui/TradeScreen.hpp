#pragma once

#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "item/Shop.hpp"
#include "raylib.h"
#include "ui/ItemIcons.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// [comercio] Tela do baú e da loja: mochila à esquerda; baú ou estoque do vendedor à direita.
// Clique (ou Enter/E) passa 1 unidade para o outro lado (guardar/retirar, vender/comprar); Shift passa a
// pilha (na compra, 5). Setas/WASD navegam, Tab troca de lado, I ou Esc fecham.
class TradeScreen {
public:
    enum class Modo { Bau, Loja };

    struct Context {
        const Inventory* mochila = nullptr;
        const Inventory* bau = nullptr;
        const ShopDef* loja = nullptr;
        std::string racaId;
        const AbilityDatabase* habilidades = nullptr;
        ItemIcons* icons = nullptr;
    };

    struct Action {
        enum class Tipo { Nenhuma, Fechar, Guardar, Retirar, Vender, Comprar };
        Tipo tipo = Tipo::Nenhuma;
        int espaco = -1;  // Guardar/Vender: mochila; Retirar: baú
        std::string id;   // Comprar
        int qtd = 1;
    };

    void enter(Modo m);
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    void notify(const std::string& msg, bool ok);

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

    Modo modo_ = Modo::Bau;
    int foco_ = 0;
    int sel_ = 0;
    float aviso_ = 0.0f;
    bool avisoOk_ = true;
    std::string avisoTexto_;
    int confirmar_ = -1;  // espaço de item raro esperando o segundo clique para vender
    Vector2 ultimoMouse_{};
};

} // namespace warlock::fe::ui
