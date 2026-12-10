#include <doctest/doctest.h>

#include "faction/Faction.hpp"
#include "race/Race.hpp"
#include "world/GameData.hpp"

using namespace warlock;

TEST_CASE("Carrega todas as raças de assets/data") {
    RaceRegistry reg;
    std::string err;
    REQUIRE_MESSAGE(reg.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/racas.json", &err), err);
    for (const char* id : {"humano", "elfo", "anao", "orc", "androide", "robo", "ia_holografica"}) {
        CHECK_MESSAGE(reg.find(id) != nullptr, id);
    }
    CHECK(reg.find("dragao") == nullptr);
    CHECK(reg.find("anao")->corpo.altura < reg.find("humano")->corpo.altura);
    CHECK(reg.find("robo")->sintetico);
    CHECK(reg.find("anao")->nome == "Anão");
}

TEST_CASE("Atributos influenciam a ficha derivada") {
    RaceDef forte, fraco;
    forte.atributos.vigor = 10;
    fraco.atributos.vigor = 1;
    CHECK(computeStats(forte).vidaMax > computeStats(fraco).vidaMax);
    RaceDef rapido, lento;
    rapido.atributos.agilidade = 9;
    lento.atributos.agilidade = 2;
    CHECK(computeStats(rapido).velocidade > computeStats(lento).velocidade);
}

TEST_CASE("Raça duplicada é rejeitada") {
    RaceRegistry reg;
    const Json j = Json::parse(R"({"racas":[{"id":"x"},{"id":"x"}]})");
    std::string err;
    CHECK_FALSE(reg.loadFromJson(j, &err));
    CHECK(err.find("duplicada") != std::string::npos);
}

TEST_CASE("Relações de facção são simétricas e limitadas") {
    FactionSystem f;
    f.setRelation("a", "b", 50);
    CHECK(f.relation("b", "a") == 50);
    f.adjustRelation("a", "b", 500);
    CHECK(f.relation("a", "b") == FactionSystem::kMax);
    f.setRelation("a", "c", -80);
    CHECK(f.attitude("c", "a") == Attitude::Hostil);
    CHECK(f.attitude("a", "z") == Attitude::Neutro);
    CHECK(f.attitude("a", "a") == Attitude::Amigavel);
}

TEST_CASE("GameData carrega facções e relações do arquivo") {
    GameData data;
    std::vector<std::string> errors;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS, &errors));
    CHECK(data.faccoes.find("uniao_sintetica") != nullptr);
    CHECK(data.faccoes.attitude("uniao_sintetica", "rede_ia") == Attitude::Amigavel);
    CHECK(data.faccoes.attitude("conselho_neon", "uniao_sintetica") == Attitude::Hostil);
}
