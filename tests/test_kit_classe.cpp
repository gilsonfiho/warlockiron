// [classes] Itens iniciais por raça e classe (#147).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "item/Inventory.hpp"
#include "progression/Progression.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const GameData& dadosKit() {
    static const GameData d = [] {
        GameData g;
        std::vector<std::string> erros;
        REQUIRE(g.loadAll(WARLOCK_TEST_ASSETS, &erros));
        return g;
    }();
    return d;
}
} // namespace

TEST_CASE("Cada raça e classe começa com o seu kit, todo utilizável no nível 1") {
    const GameData& d = dadosKit();
    for (const RaceDef& r : d.racas.all()) {
        for (const ClassDef* c : d.classes.forRace(r.id)) {
            CAPTURE(r.id);
            CAPTURE(c->id);
            const auto kit = c->kitInicial(r.id);
            REQUIRE_FALSE(kit.empty());

            Inventory inv(&d.itens);
            inv.giveStarterKit(r.id, c);
            CHECK(inv.moeda() == d.itens.config().moedaInicial);
            for (const ItemQuantity& k : kit) CHECK_MESSAGE(inv.count(k.id) == k.qtd, k.id);

            Progress p;
            const EquipContext ctx{r.id, effectiveAttributes(r, ClassTraits{c, d.classes.attributesAt(c, 1)}, p), 1};
            std::string primeiraArma;
            for (const ItemQuantity& k : kit) {
                const ItemDef* it = d.itens.find(k.id);
                REQUIRE_MESSAGE(it, k.id);
                if (!it->equipavel()) continue;
                CHECK_MESSAGE(checkRequirements(*it, ctx) == EquipResult::Ok, k.id);
                if (primeiraArma.empty() && it->slot == EquipSlot::Arma) primeiraArma = k.id;
            }
            CHECK_FALSE(primeiraArma.empty());
            for (int i = 0; i < inv.capacidade(); ++i) {
                const ItemDef* it = inv.slot(i).empty() ? nullptr : d.itens.find(inv.slot(i).id);
                if (it && it->equipavel() && inv.equipped(it->slot).empty()) inv.equip(i, ctx);
            }
            CHECK(inv.equipped(EquipSlot::Arma).id == primeiraArma);
            CHECK_FALSE((inv.equipped(EquipSlot::Torso).empty() && inv.equipped(EquipSlot::Implante).empty()));
        }
    }
}

TEST_CASE("Elfo mago começa com cajado; classe sem kit usa o da raça") {
    const GameData& d = dadosKit();
    Inventory mago(&d.itens);
    mago.giveStarterKit("elfo", d.classes.find("mago"));
    CHECK(mago.has("cajado_sete_luas"));
    CHECK_FALSE(mago.has("arco_fibra_optica"));
    CHECK_FALSE(mago.has("espada_neon"));

    const ClassDef semKit;
    Inventory anao(&d.itens);
    anao.giveStarterKit("anao", &semKit);
    CHECK(anao.has("martelo_runico"));
    CHECK(anao.has("espada_neon"));
}
