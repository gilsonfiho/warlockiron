// [forja] #182: receitas só do ferreiro, mão de obra em créditos, ordem da lista e os NPCs da ferraria.
#include <doctest/doctest.h>

#include <algorithm>
#include <set>

#include "glossary/Glossary.hpp"
#include "item/ItemView.hpp"
#include "npc/Npc.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const GameData& dados() {
    static GameData d;
    static const bool ok = d.loadAll(WARLOCK_TEST_ASSETS, nullptr);
    REQUIRE(ok);
    return d;
}

Inventory comMateriais(const ItemRecipe& r, int vezes = 1) {
    Inventory inv(&dados().itens, 60, 9999.0f);
    for (const ItemQuantity& q : r.entradas) REQUIRE(inv.add(q.id, q.qtd * vezes) == q.qtd * vezes);
    return inv;
}
} // namespace

TEST_CASE("forja: toda receita do ferreiro consome materiais e créditos e entrega o item") {
    int armas = 0, armaduras = 0, outros = 0;
    for (const ItemRecipe& r : dados().itens.receitas()) {
        if (!r.ferreiro) {
            CHECK_MESSAGE(r.creditos == 0, r.id);  // criar sozinho continua de graça
            continue;
        }
        CAPTURE(r.id);
        CHECK(r.creditos > 0);
        Inventory inv = comMateriais(r);
        inv.earn(r.creditos + 7);
        REQUIRE(inv.craft(r, r.nivel, true) == CraftResult::Ok);
        CHECK(inv.count(r.saida.id) == r.saida.qtd);
        for (const ItemQuantity& q : r.entradas) CHECK(inv.count(q.id) == 0);
        CHECK(inv.moeda() == 7);
        const ItemType t = dados().itens.find(r.saida.id)->tipo;
        ++(t == ItemType::Arma ? armas : t == ItemType::Armadura ? armaduras : outros);
    }
    CHECK(armas >= 2);
    CHECK(armaduras >= 30);
    CHECK(outros >= 2);
}

TEST_CASE("forja: longe do ferreiro, sem créditos ou sem nível nada é gasto") {
    const ItemRecipe& r = *dados().itens.findRecipe("forjar_elmo_reator");
    Inventory inv = comMateriais(r, 3);
    auto intacto = [&] {
        for (const ItemQuantity& q : r.entradas) CHECK(inv.count(q.id) == q.qtd * 3);
        CHECK(inv.count(r.saida.id) == 0);
    };
    inv.earn(r.creditos - 1);
    CHECK(inv.craft(r, 99) == CraftResult::SoNoFerreiro);
    CHECK(inv.craft(r, r.nivel - 1, true) == CraftResult::NivelInsuficiente);
    CHECK(inv.craft(r, r.nivel, true) == CraftResult::SemCreditos);
    intacto();
    CHECK(inv.moeda() == r.creditos - 1);
    // Os créditos também limitam quantas dá para fazer de uma vez.
    inv.earn(r.creditos + 1);
    CHECK(inv.craftableTimes(r) == 2);
    CHECK(inv.craft(r, r.nivel, true) == CraftResult::Ok);
    CHECK(inv.craft(r, r.nivel, true) == CraftResult::Ok);
    CHECK(inv.craft(r, r.nivel, true) == CraftResult::SemCreditos);
    CHECK(inv.moeda() == 0);
}

TEST_CASE("forja: mochila cheia não gasta materiais nem créditos") {
    const ItemRecipe& r = *dados().itens.findRecipe("forjar_espada_sucata");
    Inventory inv(&dados().itens, 2, 9999.0f);
    for (const ItemQuantity& q : r.entradas) REQUIRE(inv.add(q.id, q.qtd + 1) == q.qtd + 1);
    inv.earn(100);
    CHECK(inv.craft(r, 1, true) == CraftResult::SemEspaco);
    CHECK(inv.moeda() == 100);
    for (const ItemQuantity& q : r.entradas) CHECK(inv.count(q.id) == q.qtd + 1);
}

TEST_CASE("forja: a lista abre pelas peças que a raça veste") {
    const ItemRegistry& reg = dados().itens;
    for (const RaceDef& raca : dados().racas.all()) {
        CAPTURE(raca.id);
        RecipeQuery q;
        q.forja = true;
        q.raca = raca.id;
        const Inventory inv(&reg, 24, 999.0f);
        const std::vector<int> lista = filterRecipes(inv, q, 1);
        REQUIRE(lista.size() == reg.receitas().size());  // só muda a ordem
        CHECK(std::set<int>(lista.begin(), lista.end()).size() == lista.size());
        auto veste = [&](int i) {
            const auto& racas = reg.find(reg.receitas()[static_cast<size_t>(i)].saida.id)->requisitos.racas;
            return racas.empty() || std::find(racas.begin(), racas.end(), raca.id) != racas.end();
        };
        CHECK(reg.receitas()[static_cast<size_t>(lista.front())].ferreiro);
        CHECK(std::is_partitioned(lista.begin(), lista.end(), veste));
        // Cada raça tem ao menos três armaduras próprias para encomendar.
        CHECK(std::count_if(lista.begin(), lista.end(), [&](int i) {
            const ItemRecipe& r = reg.receitas()[static_cast<size_t>(i)];
            return r.ferreiro && !reg.find(r.saida.id)->requisitos.racas.empty() && veste(i);
        }) >= 3);
    }
}

TEST_CASE("forja: 'só possíveis' respeita quem está fazendo") {
    const ItemRecipe& r = *dados().itens.findRecipe("forjar_elmo_reator");
    Inventory inv = comMateriais(r);
    inv.earn(r.creditos);
    auto lista = [&](bool forja) {
        RecipeQuery q;
        q.soPossiveis = true;
        q.forja = forja;
        q.raca = "anao";
        const auto l = filterRecipes(inv, q, r.nivel);
        return std::any_of(l.begin(), l.end(), [&](int i) { return dados().itens.receitas()[static_cast<size_t>(i)].id == r.id; });
    };
    CHECK(lista(true));
    CHECK_FALSE(lista(false));
}

TEST_CASE("forja: o balcão e a bigorna têm NPC que abre a forja, e o glossário avisa quem faz") {
    NpcDatabase npcs;
    REQUIRE(npcs.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/npcs.json"));
    for (const char* ponto : {"forja", "bigorna"}) {
        CAPTURE(ponto);
        const auto n = std::find_if(npcs.all().begin(), npcs.all().end(),
                                    [&](const NpcDef& x) { return x.interior == "ferraria" && x.ponto == ponto; });
        REQUIRE(n != npcs.all().end());
        Json dialogo;
        REQUIRE(loadJsonFile(std::string(WARLOCK_TEST_ASSETS) + "/data/dialogos/" + n->dialogo + ".json", dialogo));
        CHECK(dialogo.dump().find("abrir_forja") != std::string::npos);
    }
    Glossary g;
    g.discoverItem("elmo_reator");
    bool avisa = false;
    for (const GlossaryEntry& e : g.entries(dados(), GlossaryCategory::Itens, "")) {
        for (const auto& [rotulo, valor] : e.detalhes) avisa = avisa || (rotulo == "Como criar" && valor.find("ferreiro") != std::string::npos);
    }
    CHECK(avisa);
}
