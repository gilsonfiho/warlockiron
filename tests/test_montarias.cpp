#include <doctest/doctest.h>
#include <algorithm>

#include "mount/Mount.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}

struct Cena {
    World w{7};
    EntityId id = kInvalidEntity;
    Cena() {
        w.setData(&dados());
        id = w.spawnCharacter("Teste", "humano", EntityKind::Player, Vec3{0, 0, 0});
    }
    Entity& p() { return *w.get(id); }
    void passos(int n, MoveInput in) {
        for (int i = 0; i < n; ++i) {
            w.setInput(id, in);
            w.update(1.0f / 60.0f);
        }
    }
};

MoveInput frente(bool correr = false) {
    MoveInput in;
    in.direcao = Vec3{0, 0, 1};
    in.correr = correr;
    return in;
}
} // namespace

TEST_CASE("montarias.json: terrestres e voadoras com lore e modelo") {
    const MountDatabase& db = dados().montarias;
    REQUIRE(db.all().size() >= 4);
    bool voadora = false, terrestre = false;
    for (const MountDef& m : db.all()) {
        INFO("montaria " << m.id);
        CHECK_FALSE(m.lore.empty());
        CHECK_FALSE(m.modelo.empty());
        CHECK(m.velocidade > 4.0f);
        (m.voa ? voadora : terrestre) = true;
    }
    CHECK(voadora);
    CHECK(terrestre);
    CHECK_FALSE(db.unlocked(1).empty());
    CHECK(db.unlocked(99).size() == db.all().size() - static_cast<size_t>(std::count_if(db.all().begin(), db.all().end(), [](const MountDef& m) { return m.exigeDoma; })));  // [fauna] as que exigem doma ficam de fora
}

TEST_CASE("montar: nível mínimo, montado anda mais rápido que correndo a pé") {
    Cena c;
    const MountDatabase& db = dados().montarias;
    const MountDef* cavalo = db.find("cavalo_baio");
    const MountDef* dragao = db.find("dragao_rubro");
    REQUIRE(cavalo);
    REQUIRE(dragao);
    REQUIRE(dragao->nivel > 1);
    CHECK(mountUp(c.w, c.p(), *dragao) == MountResult::Bloqueada);

    c.passos(120, frente(true));
    const float aPe = c.p().velocidadeAtual;
    c.p().vel = Vec3{};
    REQUIRE(mountUp(c.w, c.p(), *cavalo) == MountResult::Ok);
    CHECK(c.p().montaria.ativa());
    CHECK(mountUp(c.w, c.p(), *cavalo) == MountResult::JaMontado);
    const float energia = c.p().stats.energia;
    c.passos(180, frente(true));
    CHECK(c.p().velocidadeAtual > aPe * 1.3f);
    CHECK(c.p().stats.energia >= energia);  // galope não gasta a energia do cavaleiro
    CHECK(dismount(c.w, c.p()) == MountResult::Ok);
    CHECK_FALSE(c.p().montaria.ativa());
    CHECK(c.p().raio == doctest::Approx(0.35f).epsilon(0.5));
}

TEST_CASE("voadora: Espaço sobe, solto paira, Ctrl desce e pousa; não desmonta no ar") {
    Cena c;
    const MountDef* hipo = dados().montarias.find("hipogrifo");
    REQUIRE(hipo);
    REQUIRE(hipo->voa);
    c.p().progresso.nivel = hipo->nivel;
    REQUIRE(mountUp(c.w, c.p(), *hipo) == MountResult::Ok);

    MoveInput sobe;
    sobe.subir = true;
    c.passos(120, sobe);
    const float alto = c.p().pos.y;
    CHECK(alto > 5.0f);
    CHECK(c.p().montaria.voando);
    CHECK(dismount(c.w, c.p()) == MountResult::NoAr);

    c.passos(60, MoveInput{});  // paira
    CHECK(c.p().pos.y == doctest::Approx(alto).epsilon(0.08));

    c.passos(120, frente());  // voa mais rápido que anda
    CHECK(c.p().velocidadeAtual > hipo->velocidade);

    MoveInput desce;
    desce.descer = true;
    c.passos(600, desce);
    CHECK(c.p().pos.y == doctest::Approx(hipo->pairar));
    CHECK_FALSE(c.p().montaria.voando);
    CHECK(dismount(c.w, c.p()) == MountResult::Ok);

    // teto de voo
    REQUIRE(mountUp(c.w, c.p(), *hipo) == MountResult::Ok);
    c.passos(60 * 30, sobe);
    CHECK(c.p().pos.y <= hipo->altitudeMax + 0.01f);
}

TEST_CASE("montado e morto: cai da sela") {
    Cena c;
    const MountDef* cavalo = dados().montarias.find("cavalo_baio");
    REQUIRE(mountUp(c.w, c.p(), *cavalo) == MountResult::Ok);
    c.p().combate.vivo = false;
    c.passos(1, MoveInput{});
    CHECK_FALSE(c.p().montaria.ativa());
    CHECK(mountUp(c.w, c.p(), *cavalo) == MountResult::Morto);
}

// [montarias] issue #68: o robô industrial é pesado demais para montarias equinas.
TEST_CASE("montar: robô não monta cavalo, mas monta raptor e dragão") {
    const GameData& d = dados();
    const MountDatabase& db = d.montarias;
    for (const MountDef& m : db.all()) {
        for (const std::string& r : m.racasProibidas) {
            INFO("montaria " << m.id << " proíbe raça " << r);
            CHECK(d.racas.find(r) != nullptr);
        }
    }
    const MountDef* cavalo = db.find("cavalo_baio");
    const MountDef* corcel = db.find("corcel_neon");
    const MountDef* hipo = db.find("hipogrifo");
    const MountDef* raptor = db.find("raptor_sela");
    REQUIRE(cavalo);
    REQUIRE(corcel);
    REQUIRE(hipo);
    REQUIRE(raptor);
    CHECK_FALSE(cavalo->permiteRaca("robo"));
    CHECK_FALSE(corcel->permiteRaca("robo"));
    CHECK_FALSE(hipo->permiteRaca("robo"));
    CHECK(raptor->permiteRaca("robo"));
    for (const char* r : {"humano", "elfo", "anao", "orc", "androide"}) CHECK(cavalo->permiteRaca(r));

    // Lista do N: o robô só vê o que pode montar; sem raça não filtra
    for (const MountDef* m : db.unlocked(99, "robo")) CHECK(m->permiteRaca("robo"));
    CHECK_FALSE(db.unlocked(1, "robo").empty());
    CHECK(db.unlocked(99, "humano").size() == db.unlocked(99).size());
    CHECK(db.unlocked(99).size() == db.all().size() - static_cast<size_t>(std::count_if(db.all().begin(), db.all().end(), [](const MountDef& m) { return m.exigeDoma; })));  // [fauna] as que exigem doma ficam de fora

    World w{7};
    w.setData(&dados());
    const EntityId id = w.spawnCharacter("Unidade", "robo", EntityKind::Player, Vec3{0, 0, 0});
    Entity& robo = *w.get(id);
    robo.progresso.nivel = 99;
    for (int i = 0; i < 30; ++i) w.update(1.0f / 60.0f);  // assenta no chão
    CHECK(mountUp(w, robo, *cavalo) == MountResult::RacaIncompativel);
    CHECK(robo.montaria.id.empty());
    CHECK(mountUp(w, robo, *raptor) == MountResult::Ok);
}
