// [criacao] #125: todo material serve para algo, receitas por nível, favoritos, desmontar e o filtro da aba Receitas.
#include <doctest/doctest.h>

#include <algorithm>
#include <set>

#include "glossary/Glossary.hpp"
#include "item/ItemView.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = [] {
        std::vector<std::string> erros;
        const bool r = d.loadAll(WARLOCK_TEST_ASSETS, &erros);
        for (const std::string& e : erros) MESSAGE(e);
        return r;
    }();
    REQUIRE(ok);
    return d;
}

int valorDe(const ItemRegistry& reg, const std::vector<ItemQuantity>& itens) {
    int v = 0;
    for (const ItemQuantity& q : itens) v += reg.find(q.id)->valor * q.qtd;
    return v;
}

int espacoDe(const Inventory& inv, const std::string& id) {
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == id) return i;
    }
    return -1;
}
} // namespace

TEST_CASE("criação: todo item tem função") {
    const ItemRegistry& reg = dados().itens;
    for (const ItemDef& d : reg.all()) {
        if (d.tipo == ItemType::Material) CHECK_MESSAGE(!reg.recipesUsing(d.id).empty(), "material sem receita: " << d.id);
        else if (d.equipavel()) CHECK_MESSAGE(!reg.salvage(d).empty(), "não rende nada desmontado: " << d.id);
        else if (d.consumivel()) CHECK_MESSAGE(!functionLines(d, &dados().habilidades).empty(), "consumível sem função descrita: " << d.id);
    }
}

TEST_CASE("criação: receitas reais têm nível coerente e não dão lucro em círculo") {
    const ItemRegistry& reg = dados().itens;
    for (const ItemRecipe& r : reg.receitas()) {
        const ItemDef& saida = *reg.find(r.saida.id);
        const int custo = valorDe(reg, r.entradas);
        CHECK_FALSE_MESSAGE(r.nome.empty(), r.id);
        CHECK_MESSAGE(r.nivel >= saida.requisitos.nivel, r.id << ": cria antes de poder usar");
        // Criar vale a pena, mas não transforma sucata em fortuna.
        CHECK_MESSAGE(saida.valor * r.saida.qtd <= custo * 3, r.id);
        // Desmontar o que se criou devolve menos do que se gastou.
        if (saida.equipavel()) CHECK_MESSAGE(valorDe(reg, reg.salvage(saida)) < custo, r.id);
    }
    for (const ItemDef& d : reg.all()) {
        if (d.equipavel()) CHECK_MESSAGE(valorDe(reg, reg.salvage(d)) < d.valor, d.id);
    }
}

TEST_CASE("criação: nível, equipamento como ingrediente e favorito") {
    const ItemRegistry& reg = dados().itens;
    const ItemRecipe* r = reg.findRecipe("criar_katana_monofilamento");
    REQUIRE(r);
    Inventory inv(&reg, 24, 999.0f);
    for (const ItemQuantity& q : r->entradas) REQUIRE(inv.add(q.id, q.qtd) == q.qtd);
    REQUIRE(r->nivel > 1);
    CHECK(inv.craft(*r, 1) == CraftResult::NivelInsuficiente);
    CHECK(inv.count("espada_neon") == 1);  // nada foi gasto
    inv.setFavorite("espada_neon", true);
    CHECK(inv.craft(*r, r->nivel) == CraftResult::Favorito);
    inv.setFavorite("espada_neon", false);
    inv.setFavorite("fio_cobre", true);  // material favorito não trava
    CHECK(inv.craftableTimes(*r) == 1);
    CHECK(inv.craft(*r, r->nivel) == CraftResult::Ok);
    CHECK(inv.count("espada_neon") == 0);
    CHECK(inv.count("katana_monofilamento") == 1);
    CHECK(inv.craftableTimes(*r) == 0);
}

TEST_CASE("desmontar: troca a peça pelos materiais, respeita favorito e espaço") {
    const ItemRegistry& reg = dados().itens;
    Inventory inv(&reg, 24, 999.0f);
    inv.add("espada_sucata");
    inv.add("fio_cobre", 1);
    const int i = espacoDe(inv, "espada_sucata");
    CHECK(inv.salvage(espacoDe(inv, "fio_cobre")) == CraftResult::NaoDesmonta);
    CHECK(inv.salvage(20) == CraftResult::NaoDesmonta);
    inv.setFavorite("espada_sucata", true);
    CHECK(inv.salvage(i) == CraftResult::Favorito);
    inv.setFavorite("espada_sucata", false);
    REQUIRE(inv.salvage(i) == CraftResult::Ok);
    CHECK(inv.count("espada_sucata") == 0);
    for (const ItemQuantity& q : reg.salvage(*reg.find("espada_sucata"))) CHECK(inv.count(q.id) == q.qtd + (q.id == "fio_cobre" ? 1 : 0));
    // Sem espaço para tudo o que a peça rende: nada muda.
    Inventory cheio(&reg, 1, 999.0f);
    cheio.add("espada_sucata");
    CHECK(cheio.salvage(0) == CraftResult::SemEspaco);
    CHECK(cheio.count("espada_sucata") == 1);
}

TEST_CASE("receitas.json: dados inválidos são recusados com erro claro") {
    auto tenta = [](const char* extra, const char* parte) {
        ItemRegistry r;
        std::string err;
        const std::string base = R"({"itens":[{"id":"a","tipo":"material"},{"id":"b","tipo":"material"}],)";
        CHECK_FALSE(r.loadFromJson(Json::parse(base + extra + "}"), &err));
        CHECK_MESSAGE(err.find(parte) != std::string::npos, err);
    };
    tenta(R"("desmontar":{"marte":{"comum":[]}})", "mundo inválido 'marte'");
    tenta(R"("desmontar":{"nenhum":{"mitico":[]}})", "raridade inválida 'mitico'");
    tenta(R"("desmontar":{"nenhum":{"comum":[{"item":"sumiu"}]}})", "sumiu");
    tenta(R"("receitas":[{"id":"x","entrada":[{"item":"a"},{"item":"a"}],"saida":{"item":"b"}}])", "entrada repetida");
}

TEST_CASE("aba Receitas: categoria, busca por ingrediente e só as possíveis") {
    const ItemRegistry& reg = dados().itens;
    Inventory inv(&reg, 24, 999.0f);
    RecipeQuery q;
    CHECK(filterRecipes(inv, q, 1).size() == reg.receitas().size());
    q.categoria = Categoria::Armas;
    const auto armas = filterRecipes(inv, q, 1);
    CHECK(armas.size() >= 10);
    for (int i : armas) CHECK(reg.find(reg.receitas()[static_cast<size_t>(i)].saida.id)->tipo == ItemType::Arma);
    // Procurar o ingrediente traz exatamente as receitas em que ele entra ou que o fazem.
    q = {};
    q.busca = "nucleo de reator";
    CHECK(filterRecipes(inv, q, 1).size() == reg.recipesUsing("nucleo_reator").size() + reg.recipesMaking("nucleo_reator").size());
    q = {};
    q.soPossiveis = true;
    CHECK(filterRecipes(inv, q, 99).empty());
    inv.add("couro_de_lobo", 2);
    const auto pode = filterRecipes(inv, q, 1);
    REQUIRE(pode.size() == 1);
    CHECK(reg.receitas()[static_cast<size_t>(pode[0])].saida.id == "luvas_taticas");
}

TEST_CASE("textos: ajuda a criar, quantidades e glossário") {
    const ItemRegistry& reg = dados().itens;
    const ItemDef& sucata = *reg.find("sucata_cromo");
    CHECK(usedInText(reg, sucata, 2).find(" e mais ") != std::string::npos);
    CHECK(usedInText(reg, sucata).find(" e mais ") == std::string::npos);
    CHECK(quantitiesText(reg, {{"fio_cobre", 2}, {"sucata_cromo", 1}}) == "2x Fio de Cobre, 1x Sucata de Cromo");
    Glossary g;
    g.discoverItem("sucata_cromo");
    g.discoverItem("katana_monofilamento");
    std::set<std::string> rotulos;
    for (const GlossaryEntry& e : g.entries(dados(), GlossaryCategory::Itens, "")) {
        for (const auto& [rotulo, valor] : e.detalhes) rotulos.insert(rotulo);
    }
    for (const char* r : {"O que faz", "Ajuda a criar", "Como criar", "Desmontado rende"}) CHECK_MESSAGE(rotulos.count(r) == 1, r);
}
