#include <doctest/doctest.h>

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
    CHECK(db.unlocked(99).size() == db.all().size());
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
