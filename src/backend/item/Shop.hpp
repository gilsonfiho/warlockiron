#pragma once

#include <string>
#include <vector>

#include "city/CityLayout.hpp"
#include "item/Inventory.hpp"

namespace warlock {

// [comercio] Baú do jogador e NPC vendedor (loja.json). Lógica pura: a tela fica no frontend.
struct ShopDef {
    std::string vendedor;       // id em npcs.json
    float margem = 1.5f;        // preço de compra = valor * margem
    int capacidadeBau = 48;     // espaços do baú
    std::vector<std::string> estoque;  // ids de itens à venda (sem limite de quantidade)

    bool load(const Json& j, const ItemRegistry& itens, std::string* err = nullptr);
    int price(const ItemDef& d) const;
    // Baú vazio: um inventário sem limite de peso.
    Inventory emptyChest(const ItemRegistry& itens) const;
};

enum class TradeResult { Ok, Vazio, Missao, SemEspaco, SemSaldo, NaoVendido };
const char* describe(TradeResult r);

// Passa até `qtd` do espaço `slot` de `de` para `para` (mochila -> baú e baú -> mochila). Devolve quanto foi.
// Item de missão não entra no baú.
int transferItem(Inventory& de, int slot, int qtd, Inventory& para, TradeResult* motivo = nullptr);
// Compra `qtd` unidades: tudo ou nada.
TradeResult buyItem(const ShopDef& loja, Inventory& mochila, const std::string& id, int qtd = 1);

// Onde o vendedor e o baú ficam: calçada do ponto de partida, um ao lado do outro.
struct ShopSpots {
    Vec3 vendedor;
    Vec3 bau;
};
ShopSpots placeShop(const CityLayout& cidade);

} // namespace warlock
