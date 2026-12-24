// [comercio] #126: baú (guardar, retirar, persistir no save) e vendedor (comprar, vender, sem lucro em círculo).
#include <doctest/doctest.h>

#include <algorithm>

#include "city/CityGenerator.hpp"
#include "item/Shop.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

int espacoDe(const Inventory& inv, const std::string& id) {
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == id) return i;
    }
    return -1;
}
} // namespace

TEST_CASE("baú: guarda, devolve e persiste") {
    const GameData& d = dados();
    Inventory mochila(&d.itens);
    Inventory bau = d.loja.emptyChest(d.itens);
    mochila.add("sucata_cromo", 6);
    CHECK(transferItem(mochila, espacoDe(mochila, "sucata_cromo"), 4, bau) == 4);
    CHECK(mochila.count("sucata_cromo") == 2);
    CHECK(bau.count("sucata_cromo") == 4);

    Inventory lido = d.loja.emptyChest(d.itens);
    REQUIRE(lido.fromJson(Json::parse(bau.toJson().dump())));
    CHECK(lido.count("sucata_cromo") == 4);
    CHECK(lido.capacidade() == d.loja.capacidadeBau);

    CHECK(transferItem(lido, espacoDe(lido, "sucata_cromo"), 99, mochila) == 4);
    CHECK(mochila.count("sucata_cromo") == 6);
    CHECK(lido.count("sucata_cromo") == 0);
}

TEST_CASE("baú: aceita todo item que não é de missão, até os mais leves") {
    const GameData& d = dados();
    Inventory bau = d.loja.emptyChest(d.itens);
    for (const ItemDef& i : d.itens.all()) {
        bau.clear();
        if (!i.chave()) CHECK_MESSAGE(bau.add(i.id, i.pilha) == i.pilha, i.id);
    }
}

TEST_CASE("baú: recusa item de missão e respeita o peso da mochila") {
    const GameData& d = dados();
    Inventory mochila(&d.itens);
    Inventory bau = d.loja.emptyChest(d.itens);
    const auto chave = std::find_if(d.itens.all().begin(), d.itens.all().end(), [](const ItemDef& i) { return i.chave(); });
    REQUIRE(chave != d.itens.all().end());
    mochila.add(chave->id);
    TradeResult r = TradeResult::Ok;
    CHECK(transferItem(mochila, espacoDe(mochila, chave->id), 1, bau, &r) == 0);
    CHECK(r == TradeResult::Missao);

    Inventory apertada(&d.itens, 4, 0.0f);
    bau.add("jaqueta_kevlar");
    CHECK(transferItem(bau, espacoDe(bau, "jaqueta_kevlar"), 1, apertada, &r) == 0);
    CHECK(r == TradeResult::SemEspaco);
    CHECK(bau.count("jaqueta_kevlar") == 1);
}

TEST_CASE("loja: compra cobra o preço e vender paga menos") {
    const GameData& d = dados();
    Inventory mochila(&d.itens);
    const ItemDef& item = *d.itens.find("nanomedkit");
    CHECK(buyItem(d.loja, mochila, item.id) == TradeResult::SemSaldo);
    mochila.earn(1000);
    CHECK(buyItem(d.loja, mochila, item.id, 2) == TradeResult::Ok);
    CHECK(mochila.count(item.id) == 2);
    CHECK(mochila.moeda() == 1000 - 2 * d.loja.price(item));
    CHECK(buyItem(d.loja, mochila, "lamina_eclipse") == TradeResult::NaoVendido);
    CHECK(mochila.sell(espacoDe(mochila, item.id)) < d.loja.price(item));
}

TEST_CASE("loja: comprar ingredientes e criar não dá lucro") {
    const GameData& d = dados();
    const auto vendido = [&](const std::string& id) {
        return std::find(d.loja.estoque.begin(), d.loja.estoque.end(), id) != d.loja.estoque.end();
    };
    for (const ItemRecipe& r : d.itens.receitas()) {
        int custo = 0;
        bool todos = true;
        for (const ItemQuantity& q : r.entradas) {
            todos = todos && vendido(q.id);
            if (todos) custo += d.loja.price(*d.itens.find(q.id)) * q.qtd;
        }
        if (!todos) continue;
        const float revenda = static_cast<float>(d.itens.find(r.saida.id)->valor * r.saida.qtd) * d.itens.config().fracaoVenda;
        CHECK_MESSAGE(revenda <= static_cast<float>(custo), r.id);
    }
}

TEST_CASE("loja: vendedor existe e o baú fica ao alcance, em lugar livre") {
    const GameData& d = dados();
    const CityLayout cidade = CityGenerator(d.cidade.mundo.seed, d.cidade).generate();
    const ShopSpots s = placeShop(cidade);
    CHECK(cidade.isFree(s.vendedor, 0.5f));
    CHECK(cidade.isFree(s.bau, 0.5f));
    CHECK(distanceXZ(s.vendedor, s.bau) >= 2.5f);
    CHECK(distanceXZ(s.bau, cidade.spawnPoint()) < 25.0f);
}
