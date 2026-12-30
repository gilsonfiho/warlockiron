// [comercio] #126 e #181: baú (guardar, retirar, persistir no save) e vendedor (comprar, vender, sem lucro em círculo).
#include <doctest/doctest.h>

#include <algorithm>

#include "city/CityGenerator.hpp"
#include "item/Shop.hpp"
#include "npc/NpcSystem.hpp"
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
    Inventory bau = d.lojas.emptyChest(d.itens);
    mochila.add("sucata_cromo", 6);
    CHECK(transferItem(mochila, espacoDe(mochila, "sucata_cromo"), 4, bau) == 4);
    CHECK(mochila.count("sucata_cromo") == 2);
    CHECK(bau.count("sucata_cromo") == 4);

    Inventory lido = d.lojas.emptyChest(d.itens);
    REQUIRE(lido.fromJson(Json::parse(bau.toJson().dump())));
    CHECK(lido.count("sucata_cromo") == 4);
    CHECK(lido.capacidade() == d.lojas.capacidadeBau);

    CHECK(transferItem(lido, espacoDe(lido, "sucata_cromo"), 99, mochila) == 4);
    CHECK(mochila.count("sucata_cromo") == 6);
    CHECK(lido.count("sucata_cromo") == 0);
}

TEST_CASE("baú: aceita todo item que não é de missão, até os mais leves") {
    const GameData& d = dados();
    Inventory bau = d.lojas.emptyChest(d.itens);
    for (const ItemDef& i : d.itens.all()) {
        bau.clear();
        if (!i.chave()) CHECK_MESSAGE(bau.add(i.id, i.pilha) == i.pilha, i.id);
    }
}

TEST_CASE("baú: recusa item de missão e respeita o peso da mochila") {
    const GameData& d = dados();
    Inventory mochila(&d.itens);
    Inventory bau = d.lojas.emptyChest(d.itens);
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
    const ShopDef& nadir = *d.lojas.find("nadir_troca");
    Inventory mochila(&d.itens);
    const ItemDef& item = *d.itens.find("nanomedkit");
    CHECK(buyItem(nadir, mochila, item.id) == TradeResult::SemSaldo);
    mochila.earn(1000);
    CHECK(buyItem(nadir, mochila, item.id, 2) == TradeResult::Ok);
    CHECK(mochila.count(item.id) == 2);
    CHECK(mochila.moeda() == 1000 - 2 * nadir.price(item));
    CHECK(buyItem(nadir, mochila, "lamina_eclipse") == TradeResult::NaoVendido);
    CHECK(mochila.sell(espacoDe(mochila, item.id)) < nadir.price(item));
}

TEST_CASE("loja: comprar ingredientes em qualquer balcão e criar não dá lucro") {
    const GameData& d = dados();
    // Menor preço em créditos entre as lojas que vendem; 0 = ninguém vende.
    const auto custoDe = [&](const std::string& id) {
        int menor = 0;
        for (const ShopDef& l : d.lojas.lojas) {
            if (l.troca || !l.sells(id)) continue;
            const int p = l.price(*d.itens.find(id));
            menor = menor == 0 ? p : std::min(menor, p);
        }
        return menor;
    };
    for (const ItemRecipe& r : d.itens.receitas()) {
        int custo = 0;
        bool todos = true;
        for (const ItemQuantity& q : r.entradas) {
            const int p = custoDe(q.id);
            todos = todos && p > 0;
            custo += p * q.qtd;
        }
        if (!todos) continue;
        const float revenda = static_cast<float>(d.itens.find(r.saida.id)->valor * r.saida.qtd) * d.itens.config().fracaoVenda;
        CHECK_MESSAGE(revenda <= static_cast<float>(custo), r.id);
    }
}

TEST_CASE("loja: comprar equipamento para desmontar não dá lucro") {
    const GameData& d = dados();
    for (const ShopDef& l : d.lojas.lojas) {
        for (const std::string& id : l.estoque) {
            int rende = 0;
            const ItemDef& item = *d.itens.find(id);
            for (const ItemQuantity& q : d.itens.salvage(item)) rende += d.itens.find(q.id)->valor * q.qtd;
            CHECK_MESSAGE(static_cast<float>(rende) * d.itens.config().fracaoVenda <= static_cast<float>(l.price(item)), id);
        }
    }
}

// [shopping] #181
TEST_CASE("shopping: cada balcão tem um NPC com loja e diálogo que a abre") {
    const GameData& d = dados();
    NpcDatabase npcs;
    REQUIRE(npcs.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/npcs.json"));
    for (const InteriorCounter& b : d.interiores.find("shopping")->balcoes) {
        CAPTURE(b.id);
        const auto n = std::find_if(npcs.all().begin(), npcs.all().end(),
                                    [&](const NpcDef& x) { return x.interior == "shopping" && x.ponto == b.id; });
        REQUIRE(n != npcs.all().end());
        const ShopDef* l = d.lojas.find(n->id);
        REQUIRE(l);
        CHECK(l->troca == (b.id == "trocas"));
        CHECK_FALSE(l->estoque.empty());
        Json dialogo;
        REQUIRE(loadJsonFile(std::string(WARLOCK_TEST_ASSETS) + "/data/dialogos/" + n->dialogo + ".json", dialogo));
        CHECK(dialogo.dump().find("abrir_loja") != std::string::npos);
    }
    for (const ShopDef& l : d.lojas.lojas) {
        CHECK_MESSAGE(std::any_of(npcs.all().begin(), npcs.all().end(), [&](const NpcDef& x) { return x.id == l.vendedor; }), l.vendedor);
    }
}

TEST_CASE("shopping: a armeira só vende armas, e lendária não se compra nem se troca") {
    const GameData& d = dados();
    for (const std::string& id : d.lojas.find("drusa_calibre")->estoque) CHECK_MESSAGE(d.itens.find(id)->tipo == ItemType::Arma, id);
    for (const ShopDef& l : d.lojas.lojas) {
        for (const std::string& id : l.estoque) CHECK_MESSAGE(d.itens.find(id)->raridade != Rarity::Lendario, id);
    }
}

TEST_CASE("shopping: troca entrega a arma, cobra a diferença e é tudo ou nada") {
    const GameData& d = dados();
    const ShopDef& vex = *d.lojas.find("vex_9");
    const ItemDef& pistola = *d.itens.find("pistola_neon");
    const ItemDef& fuzil = *d.itens.find("fuzil_nexo");
    Inventory m(&d.itens);
    m.add(pistola.id);
    m.add("nanomedkit");
    const int slot = espacoDe(m, pistola.id);
    const int falta = vex.tradePrice(pistola, fuzil);
    CHECK(falta > 0);
    CHECK(falta < vex.price(fuzil));

    CHECK(swapWeapon(vex, m, slot, fuzil.id) == TradeResult::SemSaldo);
    CHECK(m.count(pistola.id) == 1);
    m.earn(falta);
    CHECK(swapWeapon(vex, m, slot, "lamina_eclipse") == TradeResult::NaoVendido);
    CHECK(swapWeapon(vex, m, slot, pistola.id) == TradeResult::MesmoItem);
    CHECK(swapWeapon(vex, m, espacoDe(m, "nanomedkit"), fuzil.id) == TradeResult::NaoArma);
    CHECK(swapWeapon(vex, m, -1, fuzil.id) == TradeResult::Vazio);
    CHECK(swapWeapon(*d.lojas.find("drusa_calibre"), m, slot, fuzil.id) == TradeResult::NaoVendido);
    CHECK(buyItem(vex, m, pistola.id) == TradeResult::NaoVendido);  // lá não se compra com crédito
    m.setFavorite(pistola.id, true);
    CHECK(swapWeapon(vex, m, slot, fuzil.id) == TradeResult::Favorito);
    m.setFavorite(pistola.id, false);
    CHECK(m.moeda() == falta);

    CHECK(swapWeapon(vex, m, slot, fuzil.id) == TradeResult::Ok);
    CHECK(m.count(pistola.id) == 0);
    CHECK(m.count(fuzil.id) == 1);
    CHECK(m.moeda() == 0);
    // Arma melhor por pior: sai de graça e sem troco.
    CHECK(swapWeapon(vex, m, espacoDe(m, fuzil.id), pistola.id) == TradeResult::Ok);
    CHECK(m.moeda() == 0);
}

TEST_CASE("shopping: troca cabe em mochila cheia, mas respeita o peso") {
    const GameData& d = dados();
    const ShopDef& vex = *d.lojas.find("vex_9");
    Inventory cheia(&d.itens, 1, 5.0f);
    cheia.add("pistola_neon");
    cheia.earn(5000);
    CHECK(swapWeapon(vex, cheia, 0, "clava_quebra_montes") == TradeResult::SemEspaco);  // 11 kg
    CHECK(cheia.count("pistola_neon") == 1);
    CHECK(cheia.moeda() == 5000);
    CHECK(swapWeapon(vex, cheia, 0, "fuzil_nexo") == TradeResult::Ok);
}

TEST_CASE("shopping: trocar e vender nunca rende mais do que vender direto") {
    const GameData& d = dados();
    const ShopDef& vex = *d.lojas.find("vex_9");
    const auto venda = [&](const ItemDef& i) { return static_cast<int>(static_cast<float>(i.valor) * d.itens.config().fracaoVenda); };
    for (const ItemDef& da : d.itens.all()) {
        if (da.tipo != ItemType::Arma) continue;
        for (const std::string& id : vex.estoque) {
            const ItemDef& quer = *d.itens.find(id);
            if (quer.id == da.id) continue;
            CHECK_MESSAGE(venda(quer) - vex.tradePrice(da, quer) <= venda(da), da.id << " -> " << id);
        }
    }
}

TEST_CASE("loja: dados inválidos são recusados") {
    const GameData& d = dados();
    ShopDatabase s;
    std::string err;
    CHECK_FALSE(s.load(Json::parse(R"({"lojas":[]})"), d.itens, &err));
    CHECK_FALSE(s.load(Json::parse(R"({"lojas":[{"vendedor":"a","titulo":"A","estoque":["nao_existe"]}]})"), d.itens, &err));
    CHECK_FALSE(s.load(Json::parse(R"({"lojas":[{"vendedor":"a","titulo":"A","troca":true,"estoque":["nanomedkit"]}]})"), d.itens, &err));
    CHECK_FALSE(s.load(Json::parse(R"({"lojas":[{"vendedor":"a","titulo":"A","estoque":[]},{"vendedor":"a","titulo":"B","estoque":[]}]})"),
                       d.itens, &err));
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
