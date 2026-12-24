#include <doctest/doctest.h>

#include "boss/Boss.hpp"
#include "dialogue/Dialogue.hpp"
#include "npc/Npc.hpp"
#include "npc/NpcSystem.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

const GameData& dados() {
    static GameData d;
    static const bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

Json exemplo() {
    return Json::parse(R"({"chefes": [{ "id": "c", "mob": "m", "nome": "C",
      "arena": { "centro": [0, 0], "raio": 10, "entrada": [0, -8], "nascimento": [0, 8] },
      "flag_descer": "d", "flag_despertar": "a", "flag_vitoria": "v",
      "fases": [
        { "vida_ate": 1, "nome": "um", "intervalo": 2, "ataques": [{ "tipo": "marca", "raio": 2, "preparo": 1, "dano": 5 }] },
        { "vida_ate": 0.6, "nome": "dois", "intervalo": 1, "reforco": { "quantidade": 2 },
          "ataques": [{ "tipo": "anel", "raio": 8, "raio_interno": 3, "preparo": 1, "dano": 9 }] },
        { "vida_ate": 0.3, "nome": "três", "intervalo": 1, "ataques": [{ "tipo": "pulso", "raio": 4, "preparo": 1, "dano": 9 }] }
      ],
      "variantes": [{ "flag": "lado", "reforco": "ajudante", "ajuda": { "tipo": "cura", "intervalo": 5, "valor": 10 } }]
    }]})");
}

std::vector<BossEvent> roda(BossFight& f, float segundos, float vida, const Vec3& jogador = {3, 0, 0}) {
    std::vector<BossEvent> todos;
    for (float t = 0; t < segundos; t += 0.05f) {
        for (const BossEvent& e : f.update(0.05f, vida, {}, jogador)) todos.push_back(e);
    }
    return todos;
}

int conta(const std::vector<BossEvent>& v, BossEvent::Tipo t) {
    int n = 0;
    for (const BossEvent& e : v) n += e.tipo == t;
    return n;
}

} // namespace

TEST_CASE("Chefe: avisa antes de acertar e as fases só avançam") {
    BossDatabase db;
    REQUIRE(db.loadFromJson(exemplo()));
    BossFight f;
    f.start(*db.find("c"), {});
    auto ev = roda(f, 0.1f, 1.0f);
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == BossEvent::Tipo::Fase);
    CHECK(f.phaseIndex() == 0);

    ev = roda(f, 2.0f, 1.0f, {5, 0, 0});
    REQUIRE(conta(ev, BossEvent::Tipo::Preparo) == 1);
    CHECK(conta(ev, BossEvent::Tipo::Golpe) == 0);
    REQUIRE(f.pending());
    CHECK(f.pending()->centro.x == doctest::Approx(5.0f));  // marca onde o jogador estava
    ev = roda(f, 1.1f, 1.0f, {0, 0, 0});
    REQUIRE(conta(ev, BossEvent::Tipo::Golpe) == 1);
    const BossStrike g = ev.back().golpe;
    CHECK(g.hits({5, 0, 0}));
    CHECK_FALSE(g.hits({0, 0, 0}));  // saiu a tempo

    ev = roda(f, 0.1f, 0.59f);
    CHECK(conta(ev, BossEvent::Tipo::Fase) == 1);
    CHECK(f.phaseIndex() == 1);
    CHECK(f.reinforcementMob().empty());  // sem variante não há quem venha
    roda(f, 0.1f, 1.0f);
    CHECK(f.phaseIndex() == 1);  // curar não volta a fase
}

TEST_CASE("Chefe: golpe que pula uma fase avisa as duas, anel poupa perto e longe") {
    BossDatabase db;
    REQUIRE(db.loadFromJson(exemplo()));
    BossFight f;
    f.start(*db.find("c"), {"lado"});
    roda(f, 0.1f, 1.0f);
    const auto ev = roda(f, 0.05f, 0.1f);
    CHECK(conta(ev, BossEvent::Tipo::Fase) == 2);
    CHECK(f.phaseIndex() == 2);

    BossStrike anel{db.find("c")->fases[1].ataques[0], {}, 0.0f};
    CHECK_FALSE(anel.hits({1, 0, 0}, 0.35f));
    CHECK(anel.hits({5, 0, 0}, 0.35f));
    CHECK_FALSE(anel.hits({9, 0, 0}, 0.35f));
}

TEST_CASE("Chefe: variante da facção ajuda, morte e recomeço zeram a luta") {
    BossDatabase db;
    REQUIRE(db.loadFromJson(exemplo()));
    BossFight f;
    f.start(*db.find("c"), {"lado"});
    REQUIRE(f.variant());
    CHECK(conta(roda(f, 5.2f, 0.5f), BossEvent::Tipo::Ajuda) == 1);
    CHECK(f.reinforcementMob() == "ajudante");
    CHECK(roda(f, 3.0f, 0.0f).empty());  // caído não ataca
    f.start(*db.find("c"), {});
    CHECK(f.phaseIndex() == -1);
    CHECK_FALSE(f.variant());
    CHECK_FALSE(f.pending());
}

TEST_CASE("Chefe: o reforço luta com o dano da variante e não desiste") {
    Json j = exemplo();
    j["chefes"][0]["variantes"][0]["reforco_dano"] = 0.5;
    BossDatabase db;
    REQUIRE(db.loadFromJson(j));
    MobDef mob;
    mob.dano = 0.8f;
    BossFight f;
    f.start(*db.find("c"), {"lado"});
    CHECK(f.reinforcement(mob).dano == doctest::Approx(0.4f));
    CHECK(f.reinforcement(mob).implacavel);
    f.start(*db.find("c"), {});
    CHECK(f.reinforcement(mob).dano == doctest::Approx(0.8f));
    j["chefes"][0]["variantes"][0]["reforco_dano"] = 0;
    CHECK_FALSE(db.loadFromJson(j));
}

TEST_CASE("Chefe: chefes.json inválido é recusado") {
    BossDatabase db;
    Json umaFase = exemplo();
    umaFase["chefes"][0]["fases"] = Json::array({exemplo()["chefes"][0]["fases"][0]});
    CHECK_FALSE(db.loadFromJson(umaFase));
    Json foraDeOrdem = exemplo();
    foraDeOrdem["chefes"][0]["fases"][2]["vida_ate"] = 0.9;
    CHECK_FALSE(db.loadFromJson(foraDeOrdem));
    CHECK(db.all().empty());
}

TEST_CASE("Chefe: os dados do jogo batem entre si") {
    const GameData& d = dados();
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(d.dataPath("dialogos")));
    NpcDatabase npcs;
    REQUIRE(npcs.loadFromFile(d.dataPath("npcs.json")));
    REQUIRE_FALSE(d.chefes.all().empty());
    for (const BossDef& c : d.chefes.all()) {
        const MobDef* m = d.mobs.find(c.mob);
        REQUIRE(m);
        CHECK(m->chefe);
        CHECK(m->implacavel);
        CHECK(d.drops.find(m->drops));
        CHECK(c.fases.size() >= 2);
        CHECK(distanceXZ(c.entrada, c.centro) <= c.raio);
        CHECK(distanceXZ(c.nascimento, c.centro) <= c.raio);
        CHECK(npcs.find(c.npc));
        const std::set<std::string> flags = dialogos.definedFlags();
        CHECK(flags.count(c.descer) == 1);
        CHECK(flags.count(c.despertar) == 1);
        CHECK(c.variant({"lado_conselho"}));
        CHECK(c.variant({"lado_circulo"}));
        for (const BossVariant& v : c.variantes) CHECK(d.mobs.find(v.reforco));
    }
    // A queda do chefe conta para a missão que encerra a campanha.
    const QuestDef* q = d.missoes.find("a_ultima_noite");
    REQUIRE(q);
    CHECK(q->objetivos.front().alvo == d.chefes.all().front().mob);
}

TEST_CASE("Chefe: mob implacável não desiste nem se cura quando o jogador se afasta") {
    World w(1);
    w.setData(&dados());
    CombatSystem combat;
    NpcSystem npcs(1);
    npcs.setCombat(&combat);
    const EntityId id = npcs.spawn(w, dados().mobs.toNpcDef(*dados().mobs.find("o_chamador")), {});
    w.get(id)->mobId = "o_chamador";
    const EntityId pl = w.spawnCharacter("Rook", "humano", EntityKind::Player, {4, 0, 0});
    npcs.update(w, 1.0f / 60.0f);
    REQUIRE(npcs.find(id)->emCombate);
    w.get(pl)->pos = {34, 0, 0};  // além de raio_perder
    w.get(id)->stats.vida = 10.0f;
    npcs.update(w, 1.0f / 60.0f);
    CHECK(npcs.find(id)->emCombate);
    CHECK(w.get(id)->stats.vida == doctest::Approx(10.0f));
}
