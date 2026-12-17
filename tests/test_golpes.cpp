#include <doctest/doctest.h>

#include "combat/CombatSystem.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

struct Arena {
    World w{7};
    CombatSystem c;
    EntityId pid = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    Arena() {
        w.setData(&dados());
        pid = w.spawnCharacter("Jogador", "humano", EntityKind::Player, Vec3{0, 0, 0}, 0.0f);
        alvo = w.spawnCharacter("Sucata", "androide", EntityKind::Npc, Vec3{0, 0, 1.2f}, kPi);
        w.get(alvo)->stats.vida = w.get(alvo)->stats.vidaMax = 1e6f;
    }
    Entity& p() { return *w.get(pid); }
    // Espera a recarga acabar (dentro da janela de combo) e recarrega a energia.
    void esperaRecarga() {
        while (p().combate.recarga > 0.0f) c.update(w, 1.0f / 60.0f);
        p().stats.energia = p().stats.energiaMax;
    }
    float golpe(AttackInput in) {
        const float antes = w.get(alvo)->stats.vida;
        const float mira = 0.0f;
        bool golpeou = false;
        c.attack(w, pid, &mira, &golpeou, in);
        CHECK(golpeou);
        return antes - w.get(alvo)->stats.vida;
    }
};
} // namespace

TEST_CASE("combate.json traz golpes, combos e o que sai de cada botão") {
    const CombatDefs& d = dados().combate;
    REQUIRE(d.findStrike(d.golpesRegras.leve) != nullptr);
    REQUIRE(d.findStrike(d.golpesRegras.forte) != nullptr);
    REQUIRE(d.findStrike(d.golpesRegras.aereo) != nullptr);
    CHECK(d.findStrike("chute")->anim == StrikeAnim::Chute);
    CHECK(d.findStrike("voadora")->anim == StrikeAnim::Voadora);
    CHECK(d.golpesRegras.janelaCombo > 0.0f);
    REQUIRE(d.combos.size() >= 3);
    for (const ComboDef& c : d.combos) {
        INFO("combo " << c.id);
        CHECK(d.findStrike(c.golpe) != nullptr);
        CHECK(c.sequencia.size() >= 2);
    }
}

TEST_CASE("golpes e combos inválidos são recusados") {
    CombatDefs d;
    std::string err;
    Json j = Json::parse(R"({"armas":[{"id":"punhos"}],
        "golpes":[{"id":"soco","anim":"mortal"}]})");
    CHECK_FALSE(d.loadFromJson(j, &err));
    CHECK(err.find("anim") != std::string::npos);
    j = Json::parse(R"({"armas":[{"id":"punhos"}],
        "golpes":[{"id":"soco"},{"id":"chute"},{"id":"voadora"}],
        "combos":[{"id":"x","sequencia":["leve","pulo"],"golpe":"chute"}]})");
    CHECK_FALSE(d.loadFromJson(j, &err));
    j = Json::parse(R"({"armas":[{"id":"punhos"}],
        "golpes":[{"id":"soco"},{"id":"chute"}],
        "golpes_regras":{"aereo":"inexistente"}})");
    CHECK_FALSE(d.loadFromJson(j, &err));
}

TEST_CASE("clique direito é chute: mais dano, mais custo e mais recarga que o murro") {
    Arena a;
    const float energia = a.p().stats.energia;
    const float murro = a.golpe(AttackInput::Leve);
    const float custoMurro = energia - a.p().stats.energia;
    const float recargaMurro = a.p().combate.recarga;
    CHECK(a.p().combate.golpe == "soco");
    // Espera a janela de combo fechar para o chute sair sozinho.
    for (int i = 0; i < 180; ++i) a.c.update(a.w, 1.0f / 60.0f);
    a.p().stats.energia = energia;
    const float chute = a.golpe(AttackInput::Forte);
    CHECK(a.p().combate.golpe == "chute");
    CHECK(a.p().combate.golpeAnim == static_cast<uint8_t>(StrikeAnim::Chute));
    CHECK(chute > murro * 1.5f);
    CHECK(energia - a.p().stats.energia > custoMurro);
    CHECK(a.p().combate.recarga > recargaMurro);
}

TEST_CASE("murro, murro, chute vira o chute giratório e atordoa") {
    Arena a;
    std::vector<CombatEvent> ev;
    a.golpe(AttackInput::Leve);
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "direto");  // um-dois no caminho
    a.esperaRecarga();
    a.c.takeEvents();
    const float dano = a.golpe(AttackInput::Forte);
    CHECK(a.p().combate.golpe == "chute_giratorio");
    CHECK(a.p().combate.combos >= 2);
    CHECK(a.p().combate.comboSeq.empty());  // combo fechado: a sequência zera
    CHECK(dano > 0.0f);
    CHECK(a.w.get(a.alvo)->combate.atordoado > 0.0f);
    ev = a.c.takeEvents();
    bool temCombo = false;
    for (const CombatEvent& e : ev) {
        if (e.tipo == CombatEventType::Combo) {
            temCombo = true;
            CHECK(e.golpe.find("chute") != std::string::npos);
        }
        if (e.tipo == CombatEventType::Acerto) CHECK(e.golpe == "Chute Giratório");
    }
    CHECK(temCombo);
    // Atordoado não golpeia.
    Entity& alvo = *a.w.get(a.alvo);
    alvo.combate.recarga = 0.0f;
    CHECK_FALSE(a.c.canAttack(a.w, alvo));
}

TEST_CASE("três murros fecham no gancho; fora da janela o combo recomeça") {
    Arena a;
    a.golpe(AttackInput::Leve);
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "gancho");

    // Depois do combo, um murro é só um murro.
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "soco");
    // Janela fechou: o próximo murro não emenda no um-dois.
    for (int i = 0; i < 180; ++i) a.c.update(a.w, 1.0f / 60.0f);
    CHECK(a.p().combate.comboSeq.empty());
    a.p().stats.energia = a.p().stats.energiaMax;
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "soco");
}

TEST_CASE("pular e chutar é voadora: avança e alcança mais longe") {
    Arena a;
    a.w.get(a.alvo)->pos = Vec3{0, 0, 2.3f};  // longe para murro e chute no chão
    a.p().noChao = false;
    a.p().pos.y = 0.4f;
    a.w.get(a.alvo)->pos.y = 0.0f;
    const float dano = a.golpe(AttackInput::Forte);
    CHECK(a.p().combate.golpe == "voadora");
    CHECK(a.p().combate.golpeNoAr);
    CHECK(a.p().vel.z > 3.0f);  // impulso para a frente (yaw 0 = +Z)
    CHECK(dano > 0.0f);

    // No chão, o mesmo alvo está fora do alcance do chute.
    Arena b;
    b.w.get(b.alvo)->pos = Vec3{0, 0, 2.3f};
    const float antes = b.w.get(b.alvo)->stats.vida;
    const float mira = 0.0f;
    b.c.attack(b.w, b.pid, &mira, nullptr, AttackInput::Forte);
    CHECK(b.w.get(b.alvo)->stats.vida == doctest::Approx(antes));
}

TEST_CASE("sem golpes no JSON o ataque usa só a arma (compatível)") {
    CombatDefs d;
    Json j = Json::parse(R"({"armas":[{"id":"punhos","dano":10}]})");
    REQUIRE(d.loadFromJson(j));
    CHECK(d.golpes.empty());
    GameData gd = dados();
    gd.combate = d;
    World w(3);
    w.setData(&gd);
    CombatSystem c;
    const EntityId pid = w.spawnCharacter("J", "humano", EntityKind::Player, Vec3{}, 0.0f);
    const StrikeChoice s = c.chooseStrike(w, *w.get(pid), AttackInput::Forte);
    CHECK(s.golpe == nullptr);
    CHECK(s.combo == nullptr);
}

TEST_CASE("[#60] ritmo_acoes encurta recarga e trava dos golpes do jogador") {
    const CombatDefs& d = dados().combate;
    CHECK(d.regras.ritmoAcoes > 1.0f);  // o jogo vem mais rápido que a tabela das armas
    Arena a;
    const WeaponDef& punhos = *d.find("punhos");
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.recarga == doctest::Approx(punhos.recarga / d.regras.ritmoAcoes));
    CHECK(a.p().combate.travaGolpe == doctest::Approx(punhos.travaGolpe / d.regras.ritmoAcoes));

    CombatDefs padrao;
    std::string err;
    REQUIRE(padrao.loadFromJson(Json::parse(R"({"armas":[{"id":"punhos"}],
        "golpes":[{"id":"soco"},{"id":"chute"},{"id":"voadora"}]})"), &err));
    CHECK(padrao.regras.ritmoAcoes == doctest::Approx(1.0f));  // sem a chave: valores da tabela
}
