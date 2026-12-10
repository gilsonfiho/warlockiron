#include <doctest/doctest.h>

#include <set>

#include "glossary/Glossary.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}
} // namespace

TEST_CASE("lore: lore.json carrega e referencia ids que existem") {
    std::vector<std::string> erros;
    GameData d;
    CHECK(d.loadAll(WARLOCK_TEST_ASSETS, &erros));
    for (const auto& e : erros) MESSAGE(e);
    CHECK(erros.empty());

    const LoreDatabase& l = data().lore;
    CHECK(l.cidade() == "Nexo");
    REQUIRE(l.mundos().size() == 2);
    std::set<std::string> lados;
    for (const LoreWorld& w : l.mundos()) lados.insert(w.lado);
    CHECK(lados == std::set<std::string>{"tecnologico", "arcano"});
    CHECK(l.find("convergencia") != nullptr);
    CHECK(l.find("dragoes") != nullptr);

    // Linha do tempo em ordem e passando pela Convergência (ano 0).
    const auto& t = l.linhaDoTempo();
    REQUIRE(t.size() >= 5);
    bool temZero = false;
    for (size_t i = 0; i < t.size(); ++i) {
        if (i) CHECK(t[i - 1].ano <= t[i].ano);
        temZero = temZero || t[i].ano == 0;
    }
    CHECK(temZero);

    // Toda raça e toda facção têm leitura no cânone; ids únicos.
    std::set<std::string> ids;
    for (const LoreEntry& e : l.entries()) {
        CHECK_MESSAGE(ids.insert(e.id).second, e.id);
        CHECK_FALSE(e.texto.empty());
    }
    for (const RaceDef& r : data().racas.all()) CHECK_MESSAGE(l.find("raca_" + r.id) != nullptr, r.id);
    for (const FactionDef& f : data().faccoes.all()) CHECK_MESSAGE(l.find("faccao_" + f.id) != nullptr, f.id);
}

TEST_CASE("lore: o mistério da campanha nunca aparece no jogo") {
    for (const LoreEntry& e : data().lore.entries()) {
        CHECK(e.texto.find("#12") == std::string::npos);
        for (const auto& [r, v] : e.detalhes) CHECK(v.find("Entremundo") == std::string::npos);
    }
}

TEST_CASE("lore: crônicas no glossário sempre reveladas, com nome dos dados") {
    Glossary g;
    const auto c = g.entries(data(), GlossaryCategory::Cronicas);
    REQUIRE(static_cast<int>(c.size()) == g.total(data(), GlossaryCategory::Cronicas));
    CHECK(g.known(data(), GlossaryCategory::Cronicas) == g.total(data(), GlossaryCategory::Cronicas));
    bool achouElfo = false;
    for (const GlossaryEntry& e : c) {
        CHECK(e.revelado);
        CHECK(e.nome != "???");
        if (e.id == "raca_elfo") {
            achouElfo = true;
            CHECK(e.nome == data().racas.find("elfo")->nome);
            CHECK(e.lado == "arcano");
        }
    }
    CHECK(achouElfo);
    const auto busca = g.entries(data(), GlossaryCategory::Cronicas, "convergencia");
    REQUIRE_FALSE(busca.empty());
    CHECK(busca.front().id == "convergencia");
    // Ano relativo à Convergência.
    CHECK(loreYearLabel(0) == "Ano zero");
    CHECK(loreYearLabel(-12) == "12 anos antes da Convergência");
    CHECK(loreYearLabel(23) == "Ano 23 depois da Convergência");
}
