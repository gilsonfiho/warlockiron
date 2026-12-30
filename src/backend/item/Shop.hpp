#pragma once

#include <string>
#include <vector>

#include "city/CityLayout.hpp"
#include "item/Inventory.hpp"

namespace warlock {

// [comercio] Lojas de NPC e baú do jogador (loja.json). Lógica pura: a tela fica no frontend.
struct ShopDef {
    std::string vendedor;       // id em npcs.json
    std::string titulo;         // nome da loja na tela
    float margem = 1.5f;        // preço de compra = valor * margem
    bool troca = false;         // [shopping] balcão de trocas: arma do jogador + diferença em créditos por outra arma
    float fracaoTroca = 0.75f;  // [shopping] fração do valor da arma entregue que abate do preço (na troca)
    std::vector<std::string> estoque;  // ids de itens à venda (sem limite de quantidade)

    int price(const ItemDef& d) const;
    bool sells(const std::string& id) const;
    // [shopping] Créditos que faltam para levar `quer` entregando `da`. Nunca negativo: a troca não devolve créditos.
    int tradePrice(const ItemDef& da, const ItemDef& quer) const;
};

struct ShopDatabase {
    int capacidadeBau = 48;  // espaços do baú
    std::vector<ShopDef> lojas;

    bool load(const Json& j, const ItemRegistry& itens, std::string* err = nullptr);
    const ShopDef* find(const std::string& vendedor) const;
    // Baú vazio: um inventário sem limite de peso.
    Inventory emptyChest(const ItemRegistry& itens) const;
};

enum class TradeResult { Ok, Vazio, Missao, SemEspaco, SemSaldo, NaoVendido, NaoArma, Favorito, MesmoItem };
const char* describe(TradeResult r);

// Passa até `qtd` do espaço `slot` de `de` para `para` (mochila -> baú e baú -> mochila). Devolve quanto foi.
// Item de missão não entra no baú.
int transferItem(Inventory& de, int slot, int qtd, Inventory& para, TradeResult* motivo = nullptr);
// Compra `qtd` unidades: tudo ou nada.
TradeResult buyItem(const ShopDef& loja, Inventory& mochila, const std::string& id, int qtd = 1);
// [shopping] A arma do espaço `slot` pode ser entregue na troca? Só arma da mochila, sem estrela de favorito.
TradeResult canOffer(const Inventory& mochila, int slot);
// [shopping] Entrega a arma do espaço `slot` e a diferença em créditos e recebe `id`: tudo ou nada.
TradeResult swapWeapon(const ShopDef& loja, Inventory& mochila, int slot, const std::string& id);

// Onde o vendedor e o baú ficam: calçada do ponto de partida, um ao lado do outro.
struct ShopSpots {
    Vec3 vendedor;
    Vec3 bau;
};
ShopSpots placeShop(const CityLayout& cidade);

} // namespace warlock
