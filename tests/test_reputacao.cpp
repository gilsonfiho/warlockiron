#include <doctest/doctest.h>

#include <filesystem>

#include "campaign/Area.hpp"
#include "city/CityGenerator.hpp"
#include "dialogue/Dialogue.hpp"
#include "faction/Reputation.hpp"
#include "quest/Quest.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

ReputationDefs exemploDefs() {
    ReputationDefs d;
    std::string err;
    REQUIRE_MESSAGE(d.loadFromJson(Json::parse(R"({"inicial": {"padrao": 0, "propria_faccao": 10}, "faixas": [
        {"min": -100, "nome": "ruim"}, {"min": -10, "nome": "neutro"}, {"min": 25, "nome": "bom"}]})"), &err), err);
    return d;
}

bool falha(const char* json) {
    ReputationDefs d;
    std::string err;
    return !d.loadFromJson(Json::parse(json), &err) && !err.empty();
}

} // namespace

TEST_CASE("Reputação: faixas e valores iniciais vêm dos dados") {
    const ReputationDefs d = exemploDefs();
    CHECK(d.tier(-100)->nome == "ruim");
    CHECK(d.tier(-11)->nome == "ruim");
    CHECK(d.tier(-10)->nome == "neutro");
    CHECK(d.tier(24)->nome == "neutro");
    CHECK(d.tier(100)->nome == "bom");
    CHECK(falha(R"({})"));
    CHECK(falha(R"({"faixas": []})"));
    CHECK(falha(R"({"faixas": [{"min": 0, "nome": "a"}]})"));
    CHECK(falha(R"({"faixas": [{"min": -100, "nome": "a"}, {"min": -100, "nome": "b"}]})"));
}

TEST_CASE("Reputação: soma, limites e avisos") {
    const ReputationDefs d = exemploDefs();
    Reputation r;
    r.bind(&d);
    r.reset("elfos");
    CHECK(r.value("elfos") == 10);
    CHECK(r.value("conselho") == 0);
    r.adjust("conselho", 15);
    r.adjust("conselho", -5);
    r.adjust("elfos", 200);
    r.adjust("", 10);
    CHECK(r.value("conselho") == 10);
    CHECK(r.value("elfos") == Reputation::kMax);
    const auto m = r.takeChanges();
    REQUIRE(m.size() == 2);
    CHECK(m[0].delta == 10);
    CHECK(m[1].delta == 90);  // só o que coube
    CHECK(r.takeChanges().empty());
    r.adjust("conselho", -500);
    CHECK(r.value("conselho") == Reputation::kMin);
    r.takeChanges();
    r.adjust("x", 5);
    r.adjust("x", -5);
    CHECK(r.takeChanges().empty());  // deu na mesma: não avisa
}

TEST_CASE("Reputação: a mesma fala só conta uma vez, inclusive depois do save") {
    const ReputationDefs d = exemploDefs();
    FactionSystem fac;
    REQUIRE(fac.loadFromJson(Json::parse(R"({"faccoes": [{"id": "x"}, {"id": "y"}]})")));
    DialogueRegistry reg;
    REQUIRE(reg.loadFromJson(Json::parse(R"({"id": "d", "inicio": "a", "nos": {
        "a": {"texto": "t", "opcoes": [
          {"texto": "elogio", "acoes": [{"ajustar_relacao": 5}], "proximo": "fim"},
          {"texto": "porta", "condicoes": [{"reputacao": {"faccao": "x", "min": 5}}], "proximo": "fim"},
          {"texto": "frio", "condicoes": [{"reputacao": {"faccao": "x", "max": 4}}], "proximo": "fim"}]}}})")));
    Reputation r;
    r.bind(&d);
    r.reset("y");
    auto conversa = [&](Reputation& rep) {
        DialogueContext ctx;
        ctx.faccoes = &fac;
        ctx.reputacao = &rep;
        ctx.faccaoJogador = "y";
        ctx.faccaoNpc = "x";
        DialogueSession s;
        REQUIRE(s.start(*reg.find("d"), ctx));
        REQUIRE(s.opcoes().size() == 2);
        const std::string segunda = s.opcoes()[1].texto;
        s.escolher(0);
        return segunda;
    };
    CHECK(conversa(r) == "frio");
    CHECK(conversa(r) == "porta");
    CHECK(r.value("x") == 5);
    CHECK(fac.relation("x", "y") == 10);  // a relação entre facções segue como antes

    QuestDatabase vazio;
    QuestLog log;
    Reputation lida;
    lida.bind(&d);
    lida.fromJson(Json::parse(r.toJson().dump()), "y", vazio, log);
    CHECK(lida.value("x") == 5);
    conversa(lida);
    CHECK(lida.value("x") == 5);
    lida.fromJson(Json::parse(R"({"valores": {"x": 900, "y": "a"}, "conversas": [3]})"), "y", vazio, log);
    CHECK(lida.value("x") == 100);
    CHECK(lida.value("y") == 10);
}

TEST_CASE("Reputação: quem é da própria facção também ganha e perde") {
    const ReputationDefs d = exemploDefs();
    FactionSystem fac;
    Reputation r;
    r.bind(&d);
    r.reset("elfos");
    DialogueContext ctx;
    ctx.faccoes = &fac;
    ctx.reputacao = &r;
    ctx.faccaoJogador = ctx.faccaoNpc = "elfos";
    DialogueAction a;
    a.tipo = DialogueAction::Tipo::AjustarRelacao;
    a.valor = -25;
    applyAction(a, ctx);
    CHECK(r.value("elfos") == -15);
    CHECK(fac.relation("elfos", "elfos") == FactionSystem::kMax);
}

TEST_CASE("Reputação: missão pode exigir um mínimo") {
    QuestDatabase db;
    std::vector<std::string> erros;
    REQUIRE(db.loadFromJson(Json::parse(R"({"id": "m", "titulo": "M",
        "requisitos": {"reputacao": [{"faccao": "x", "min": 20}]},
        "objetivos": [{"tipo": "falar", "alvo": "n", "descricao": "d"}]})"), &erros));
    int valor = 19;
    QuestLog log;
    log.bind(&db);
    CHECK_FALSE(log.available("m"));  // sem ligação com o jogo vale 0
    QuestEnv env;
    env.reputacao = [&](const std::string& f) { return f == "x" ? valor : 0; };
    log.setEnv(env);
    CHECK_FALSE(log.available("m"));
    valor = 20;
    CHECK(log.available("m"));
}

TEST_CASE("Reputação: escolha e valores sobrevivem ao arquivo de save") {
    const ReputationDefs d = exemploDefs();
    Reputation r;
    r.bind(&d);
    r.reset("y");
    r.adjust("conselho_neon", 35);
    SaveData s;
    s.extra["flags"] = Json::array({"lado_conselho"});
    s.extra["reputacao"] = r.toJson();
    const std::string path = (std::filesystem::temp_directory_path() / "warlock_test_reputacao.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    const auto lido = readSave(path, &err);
    std::filesystem::remove(path);
    REQUIRE_MESSAGE(lido.has_value(), err);
    CHECK(lido->extra["flags"][0] == "lado_conselho");
    Reputation k;
    k.bind(&d);
    k.fromJson(lido->extra["reputacao"], "y", QuestDatabase{}, QuestLog{});
    CHECK(k.value("conselho_neon") == 35);
}

TEST_CASE("Áreas: leitura, flags e barreira") {
    AreaDatabase db;
    std::string err;
    REQUIRE_MESSAGE(db.loadFromJson(Json::parse(R"({"areas": [{"id": "a", "nome": "A", "distrito": "d", "raio": 5,
        "aparece": ["ato_2"], "acesso": "passe", "negado": "não"}]})"), &err), err);
    const AreaDef* a = db.find("a");
    REQUIRE(a);
    CHECK_FALSE(a->visible({}));
    CHECK(a->visible({"ato_2"}));
    CHECK_FALSE(a->open({"ato_2"}));
    CHECK(a->open({"ato_2", "passe"}));
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"areas": [{"id": "a", "nome": "A", "distrito": "d", "negado": "n"}]})"), &err));
    CHECK(db.find("a") != nullptr);  // dado ruim não apaga o que já estava carregado

    const AreaSite s{a, {10.0f, 0.0f, 10.0f}, 5.0f};
    Vec3 p{13.0f, 1.0f, 10.0f};
    CHECK(pushOutOfArea(s, 0.4f, p));
    CHECK(p.x == doctest::Approx(15.4f));
    CHECK(p.y == doctest::Approx(1.0f));
    CHECK_FALSE(pushOutOfArea(s, 0.4f, p));
    p = s.pos;  // bem no centro ainda tem para onde sair
    CHECK(pushOutOfArea(s, 0.4f, p));
    CHECK(distanceXZ(p, s.pos) == doctest::Approx(5.4f));
}

TEST_CASE("Áreas: cabem na cidade, longe do que precisa ficar aberto") {
    GameData d;
    REQUIRE(d.loadAll(WARLOCK_TEST_ASSETS));
    REQUIRE(d.areas.all().size() == 3);
    for (const uint64_t seed : {d.cidade.mundo.seed, uint64_t{1}, uint64_t{77}}) {
        const CityLayout c = generateCity(seed, d.cidade);
        for (const AreaDef& a : d.areas.all()) {
            CAPTURE(seed);
            CAPTURE(a.id);
            AreaSite s;
            REQUIRE(placeArea(c, a, {}, s));
            CHECK(s.raio >= a.raio * 0.5f);
            CHECK(c.districtAt(s.pos)->id == a.distrito);
            CHECK(c.isFree(s.pos, s.raio + 0.5f));
            AreaSite outra;
            REQUIRE(placeArea(c, a, {}, outra));
            CHECK(distanceXZ(outra.pos, s.pos) == doctest::Approx(0.0f));  // mesmo lugar a cada carga
            REQUIRE(placeArea(c, a, {{s.pos, 12.0f}}, outra));
            CHECK(distanceXZ(outra.pos, s.pos) >= outra.raio + 12.0f);
        }
    }
}
