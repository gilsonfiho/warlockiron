#include <doctest/doctest.h>

#include "glossary/Glossary.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

const GlossaryEntry* achar(const std::vector<GlossaryEntry>& v, const std::string& id) {
    for (const GlossaryEntry& e : v) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

std::string detalhe(const GlossaryEntry& e, const std::string& rotulo) {
    for (const auto& [r, v] : e.detalhes) {
        if (r == rotulo) return v;
    }
    return {};
}
} // namespace

TEST_CASE("glossario: começa tudo oculto e conta descobertas") {
    Glossary g;
    const int totalMobs = g.total(data(), GlossaryCategory::Mobs);
    const int totalItens = g.total(data(), GlossaryCategory::Itens);
    CHECK(totalMobs >= 5);
    CHECK(totalItens > 0);
    CHECK(g.known(data(), GlossaryCategory::Mobs) == 0);
    const auto mobs = g.entries(data(), GlossaryCategory::Mobs);
    REQUIRE(static_cast<int>(mobs.size()) == totalMobs);
    for (const GlossaryEntry& e : mobs) {
        CHECK_FALSE(e.revelado);
        CHECK(e.nome == "???");
        CHECK(e.descricao.empty());
    }
    CHECK(g.discoverMob("drone_vigia"));
    CHECK_FALSE(g.discoverMob("drone_vigia"));  // repetir não conta de novo
    CHECK_FALSE(g.discoverMob(""));
    CHECK(g.known(data(), GlossaryCategory::Mobs) == 1);
    // id que não existe nos dados fica guardado, mas não entra na contagem
    g.discoverMob("mob_que_nao_existe");
    CHECK(g.known(data(), GlossaryCategory::Mobs) == 1);
}

TEST_CASE("glossario: mob revelado mostra dados de mobs.json e drops conhecidos") {
    Glossary g;
    g.discoverMob("drone_vigia");
    const auto mobs = g.entries(data(), GlossaryCategory::Mobs);
    const GlossaryEntry* e = achar(mobs, "drone_vigia");
    REQUIRE(e);
    const MobDef* def = data().mobs.find("drone_vigia");
    REQUIRE(def);
    CHECK(e->revelado);
    CHECK(e->nome == def->nome);
    CHECK(e->descricao == def->descricao);
    CHECK(detalhe(*e, "Nível") == std::to_string(def->nivel));
    CHECK_FALSE(detalhe(*e, "Distrito").empty());
    CHECK_FALSE(detalhe(*e, "Fraquezas").empty());
    // Sem itens conhecidos, os drops aparecem só como desconhecidos.
    CHECK(detalhe(*e, "Drops").find("desconhecido") != std::string::npos);
    g.discoverItem("sucata_cromo");
    const auto depois = g.entries(data(), GlossaryCategory::Mobs);
    const ItemDef* sucata = data().itens.find("sucata_cromo");
    REQUIRE(sucata);
    CHECK(detalhe(*achar(depois, "drone_vigia"), "Drops").find(sucata->nome) != std::string::npos);
}

TEST_CASE("glossario: item revelado mostra tipo, raridade e quem derruba") {
    Glossary g;
    g.discoverItem("sucata_cromo");
    auto itens = g.entries(data(), GlossaryCategory::Itens);
    const GlossaryEntry* e = achar(itens, "sucata_cromo");
    REQUIRE(e);
    CHECK(e->revelado);
    CHECK_FALSE(detalhe(*e, "Tipo").empty());
    CHECK_FALSE(detalhe(*e, "Raridade").empty());
    CHECK(detalhe(*e, "Derrubado por").find("???") != std::string::npos);  // mob ainda não visto
    g.discoverMob("drone_vigia");
    itens = g.entries(data(), GlossaryCategory::Itens);
    CHECK(detalhe(*achar(itens, "sucata_cromo"), "Derrubado por").find(data().mobs.find("drone_vigia")->nome) !=
          std::string::npos);
}

TEST_CASE("glossario: busca por nome sem acento e só nas entradas reveladas") {
    CHECK(foldSearch("Robô de CARGA") == "robo de carga");
    Glossary g;
    CHECK(g.entries(data(), GlossaryCategory::Mobs, "robo").empty());  // ainda oculto
    g.discoverMob("robo_carga");
    g.discoverMob("drone_vigia");
    const auto achados = g.entries(data(), GlossaryCategory::Mobs, "ROBO");
    REQUIRE(achados.size() == 1);
    CHECK(achados[0].id == "robo_carga");
    CHECK(g.entries(data(), GlossaryCategory::Mobs, "").size() == data().mobs.all().size() + data().mobs.fauna().size());
}

TEST_CASE("glossario: persiste no save pelo bloco extra") {
    Glossary g;
    g.discoverMob("espectro_neon");
    g.discoverItem("celula_energia");
    SaveData s;
    s.nomeJogador = "Teste";
    s.extra["glossario"] = g.toJson();
    const SaveData lido = saveFromJson(saveToJson(s));
    Glossary g2;
    g2.fromJson(lido.extra.value("glossario", Json::object()));
    CHECK(g2.knowsMob("espectro_neon"));
    CHECK(g2.knowsItem("celula_energia"));
    CHECK(g2.mobsKnown() == 1);
    CHECK(g2.itemsKnown() == 1);
    // Save sem glossário (versões antigas): começa vazio.
    Glossary g3;
    g3.fromJson(Json());
    CHECK(g3.mobsKnown() == 0);
}
