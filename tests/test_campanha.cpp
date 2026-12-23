#include <doctest/doctest.h>

#include <filesystem>
#include <functional>

#include "campaign/Campaign.hpp"
#include "dialogue/Dialogue.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

Json exemploMissoes() {
    return Json::parse(R"({"missoes": [
      { "id": "m1", "titulo": "M1", "objetivos": [{ "tipo": "falar", "alvo": "npc_a", "descricao": "d" }],
        "recompensa": { "flags": ["m1_feita"] } },
      { "id": "m2", "titulo": "M2", "requisitos": { "flag": "ato_b" },
        "objetivos": [{ "tipo": "falar", "alvo": "npc_b", "descricao": "d" }] }
    ]})");
}

// Três atos: por missão, por flag e um final que pede os dois.
Json exemploCampanha() {
    return Json::parse(R"({"inicial": "a", "atos": [
      { "id": "a", "rotulo": "ATO I", "titulo": "A", "resumo": "r", "faixa": "f", "missoes": ["m1"], "proximo": "b" },
      { "id": "b", "rotulo": "ATO II", "titulo": "B", "resumo": "r", "faixa": "f",
        "avanco": { "flag": ["escolheu", "falou"] }, "ao_entrar": ["ato_b"], "proximo": "c" },
      { "id": "c", "rotulo": "ATO III", "titulo": "C", "resumo": "r", "faixa": "f",
        "missoes": ["m2"], "avanco": { "flag": "fim" }, "proximo": "" }
    ]})");
}

struct Jogo {
    QuestDatabase missoesDb;
    CampaignDatabase db;
    QuestLog missoes;
    std::set<std::string> flags;
    Campaign campanha;

    explicit Jogo(const Json& c = exemploCampanha()) {
        std::vector<std::string> erros;
        REQUIRE(missoesDb.loadFromJson(exemploMissoes(), &erros));
        const bool ok = db.loadFromJson(c, &erros);
        CAPTURE(erros);
        REQUIRE(ok);
        missoes.bind(&missoesDb);
        QuestEnv env;
        env.flags = &flags;
        missoes.setEnv(env);
        campanha.bind(&db, &missoes, &flags);
    }
    void conclui(const std::string& missao, const std::string& npc) {
        REQUIRE(missoes.start(missao));
        missoes.onTalk(npc);
        REQUIRE(missoes.completed(missao));
    }
    std::string ato() const { return campanha.current() ? campanha.current()->id : ""; }
};

// Muda o exemplo e devolve os erros de leitura.
std::vector<std::string> errosCom(const std::function<void(Json&)>& muda) {
    Json j = exemploCampanha();
    muda(j);
    CampaignDatabase db;
    std::vector<std::string> erros;
    CHECK_FALSE(db.loadFromJson(j, &erros));
    CHECK(db.empty());  // dados quebrados nunca viram campanha pela metade
    return erros;
}

} // namespace

TEST_CASE("Campanha: jogo novo entra no ato inicial e avisa a faixa") {
    Jogo j;
    j.campanha.begin();
    CHECK(j.ato() == "a");
    const auto ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == CampaignEvent::Tipo::NovoAto);
    CHECK(ev[0].ato == "a");
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: condição não cumprida segura o ato") {
    Jogo j;
    j.campanha.begin();
    j.campanha.takeEvents();
    CHECK_FALSE(j.campanha.update());
    REQUIRE(j.missoes.start("m1"));  // ativa ainda não basta
    CHECK_FALSE(j.campanha.update());
    CHECK(j.ato() == "a");
    CHECK(j.campanha.completedActs().empty());
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: avança por missão, por flags e termina no ato final") {
    Jogo j;
    j.campanha.begin();
    j.campanha.takeEvents();

    CHECK_FALSE(j.missoes.available("m2"));  // liberada pela flag de entrada do ato b
    j.conclui("m1", "npc_a");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "b");
    CHECK(j.campanha.actCompleted("a"));
    CHECK(j.flags.count("ato_b") == 1);
    CHECK(j.missoes.available("m2"));
    auto ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].ato == "b");

    j.flags.insert("escolheu");
    CHECK_FALSE(j.campanha.update());  // faltava uma das duas flags
    j.flags.insert("falou");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "c");

    j.flags.insert("fim");
    CHECK_FALSE(j.campanha.update());  // flag sem a missão
    j.conclui("m2", "npc_b");
    j.campanha.takeEvents();
    CHECK(j.campanha.update());
    CHECK(j.campanha.finished());
    CHECK(j.campanha.current() == nullptr);
    CHECK(j.campanha.completedActs() == std::vector<std::string>{"a", "b", "c"});
    ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == CampaignEvent::Tipo::CampanhaConcluida);
    CHECK(ev[0].ato == "c");

    CHECK_FALSE(j.campanha.update());  // concluída: nada mais acontece
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: um avanço por vez, mesmo com vários atos já cumpridos") {
    Jogo j;
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    j.flags.insert({"escolheu", "falou"});
    CHECK(j.campanha.update());
    CHECK(j.ato() == "b");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "c");
}

TEST_CASE("Campanha: ato pendente não avança") {
    Json c = exemploCampanha();
    c["atos"][0]["pendente"] = true;
    Jogo j(c);
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    CHECK(j.campanha.conditionMet(*j.campanha.current()));
    CHECK_FALSE(j.campanha.update());
    CHECK(j.ato() == "a");
}

TEST_CASE("Campanha: validação da estrutura de campanha.json") {
    auto contem = [](const std::vector<std::string>& erros, const std::string& trecho) {
        CAPTURE(erros);
        for (const std::string& e : erros) {
            if (e.find(trecho) != std::string::npos) return true;
        }
        return false;
    };
    CHECK(contem(errosCom([](Json& j) { j["inicial"] = "x"; }), "ato inicial inexistente"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["proximo"] = "x"; }), "ato seguinte inexistente"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][2]["proximo"] = "a"; }), "ciclo"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["proximo"] = "c"; }), "nunca alcançado"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][1]["id"] = "a"; }), "duplicado"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0].erase("titulo"); }), "ato inválido (a)"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0].erase("missoes"); }), "sem missões nem flag"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["missoes"] = 3; }), "ato inválido (a)"));
    CHECK_FALSE(errosCom([](Json& j) { j = Json::array(); }).empty());
}

TEST_CASE("Campanha: validação de missões e flags") {
    Jogo j;
    CHECK(j.db.validateQuests(j.missoesDb));
    std::vector<std::string> erros;
    CHECK_FALSE(j.db.validateQuests(QuestDatabase{}, &erros));
    CHECK(erros.size() == 2);

    erros.clear();
    CHECK(j.db.validateFlags({"escolheu", "falou", "fim"}, &erros));
    CHECK_FALSE(j.db.validateFlags({"escolheu", "fim"}, &erros));
    REQUIRE(erros.size() == 1);
    CHECK(erros[0].find("falou") != std::string::npos);
    CHECK(j.missoesDb.definedFlags() == std::set<std::string>{"m1_feita"});
}

TEST_CASE("Campanha: ato, flags e finais persistem no arquivo de save") {
    Jogo j;
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    REQUIRE(j.campanha.update());
    j.flags.insert("escolheu");
    j.campanha.unlockEnding("final_x");

    SaveData s;
    s.extra["flags"] = Json(std::vector<std::string>(j.flags.begin(), j.flags.end()));
    s.extra["missoes"] = j.missoes.toJson();
    s.extra["campanha"] = j.campanha.toJson();
    const std::string path = (std::filesystem::temp_directory_path() / "warlock_test_campanha.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    const auto lido = readSave(path, &err);
    std::filesystem::remove(path);
    REQUIRE_MESSAGE(lido.has_value(), err);
    CHECK(lido->versao == kSaveVersao);

    Jogo k;
    for (const Json& f : lido->extra["flags"]) k.flags.insert(f.get<std::string>());
    k.missoes.fromJson(lido->extra["missoes"]);
    k.campanha.fromJson(lido->extra["campanha"]);
    CHECK(k.ato() == "b");
    CHECK(k.campanha.actCompleted("a"));
    CHECK(k.flags == j.flags);
    CHECK(k.campanha.endings() == std::set<std::string>{"final_x"});
    CHECK(k.campanha.takeEvents().empty());  // Continuar não repete a faixa
    k.flags.insert("falou");
    CHECK(k.campanha.update());  // e a história segue de onde parou
    CHECK(k.ato() == "c");
}

TEST_CASE("Campanha: campanha concluída continua concluída no save") {
    Jogo j;
    j.campanha.fromJson(Json::parse(R"({"ato":"c","concluidos":["a","b","c"],"concluida":true,"finais":[]})"));
    CHECK(j.campanha.finished());
    CHECK(j.campanha.current() == nullptr);
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: saves antigos ou estranhos abrem num ato válido") {
    Jogo j;
    for (const char* salvo : {"null", "[]", "{}", R"({"ato": 7, "concluidos": "x", "concluida": "sim", "finais": [1]})"}) {
        CAPTURE(salvo);
        j.campanha.fromJson(Json::parse(salvo));
        CHECK(j.ato() == "a");
        CHECK(j.campanha.takeEvents().size() == 1);  // vê a faixa do Ato I
    }
    // Ato removido dos dados: volta ao primeiro ainda não concluído.
    j.campanha.fromJson(Json::parse(R"({"ato": "sumiu", "concluidos": ["a", "outro"]})"));
    CHECK(j.ato() == "b");
    CHECK(j.flags.count("ato_b") == 1);
}

TEST_CASE("Campanha: atalho de depuração pula para um ato") {
    Jogo j;
    j.campanha.begin();
    CHECK_FALSE(j.campanha.jumpTo("x"));
    CHECK(j.ato() == "a");
    CHECK(j.campanha.jumpTo("c"));
    CHECK(j.ato() == "c");
    CHECK(j.campanha.completedActs() == std::vector<std::string>{"a", "b"});
    CHECK(j.flags.count("ato_b") == 1);
    CHECK(j.campanha.takeEvents().size() == 1);
}

TEST_CASE("Campanha: campanha.json do jogo é válido") {
    GameData data;
    std::vector<std::string> erros;
    const bool ok = data.loadAll(WARLOCK_TEST_ASSETS, &erros);
    CAPTURE(erros);
    REQUIRE(ok);
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(data.dataPath("dialogos")));
    std::set<std::string> flags = data.missoes.definedFlags();
    const auto dosDialogos = dialogos.definedFlags();
    CHECK(dosDialogos.count("aliado_bosque") == 1);  // definida numa opção
    CHECK(dosDialogos.count("grushna_divida") == 1);  // definida ao entrar num nó
    flags.insert(dosDialogos.begin(), dosDialogos.end());
    CHECK(data.campanha.validateFlags(flags, &erros));

    CHECK(data.campanha.all().size() == 3);
    REQUIRE(data.campanha.find(data.campanha.inicial()));
    CHECK(data.campanha.find(data.campanha.inicial())->rotulo == "ATO I");
}
