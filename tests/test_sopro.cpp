// [sopro] Sopro de fogo do dragão (issue #178).
#include <doctest/doctest.h>

#include "mount/MountBreath.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}

const Vec3 kFrente{0.0f, 0.0f, 1.0f};
constexpr float kDt = 1.0f / 60.0f;

struct Cena {
    World w{7};
    CombatSystem combate;
    EntityId id = kInvalidEntity;
    explicit Cena(int nivel = 7, const char* montaria = "dragao_rubro") {
        w.setData(&dados());
        id = w.spawnCharacter("Teste", "humano", EntityKind::Player, Vec3{});
        p().progresso.nivel = nivel;
        REQUIRE(mountUp(w, p(), *dados().montarias.find(montaria)) == MountResult::Ok);
    }
    Entity& p() { return *w.get(id); }
    // Mob que não se mexe nem morre fácil.
    EntityId mob(Vec3 pos) {
        const EntityId m = w.spawnCharacter("Alvo", "orc", EntityKind::Npc, pos);
        w.get(m)->mobId = "goblin_saqueador";
        w.get(m)->stats.vida = w.get(m)->stats.vidaMax = 1000.0f;
        return m;
    }
    float perdeu(EntityId m) { return 1000.0f - w.get(m)->stats.vida; }
    BreathResult cospe(const Vec3& mira = kFrente) { return MountBreath::start(w, combate, p(), mira); }
    void passos(float s, const Vec3& mira = kFrente) {
        for (int i = 0; i < static_cast<int>(s / kDt); ++i) MountBreath::update(w, combate, id, mira, kDt);
    }
};
} // namespace

TEST_CASE("sopro: só o dragão tem, a partir do nível 7") {
    int com = 0;
    for (const MountDef& m : dados().montarias.all()) com += m.sopro.ativo() ? 1 : 0;
    CHECK(com == 1);
    const BreathDef& b = dados().montarias.find("dragao_rubro")->sopro;
    CHECK(b.nivel == 7);
    CHECK(dados().combate.findEffect(b.efeito) != nullptr);

    Cena novato(6);
    const EntityId m = novato.mob({0, 0, 8});
    CHECK(novato.cospe() == BreathResult::Bloqueado);
    novato.passos(3.0f);
    CHECK(novato.perdeu(m) == 0.0f);

    Cena c(7);
    CHECK(c.cospe() == BreathResult::Ok);
    Cena cavalo(20, "cavalo_baio");
    CHECK(cavalo.cospe() == BreathResult::SemSopro);
}

TEST_CASE("sopro: fere todos no cone e deixa em chamas, poupa quem está atrás, longe ou é neutro") {
    Cena c;
    const EntityId perto = c.mob({0, 0, 7});
    const EntityId fundo = c.mob({1.0f, 0, 14});
    const EntityId atras = c.mob({0, 0, -7});
    const EntityId longe = c.mob({0, 0, 30});
    const EntityId neutro = c.w.spawnCharacter("Vizinho", "humano", EntityKind::Npc, Vec3{0.5f, 0, 8});
    c.w.get(neutro)->faccaoId = c.p().faccaoId;
    const float vida = c.w.get(neutro)->stats.vida;
    REQUIRE(c.cospe() == BreathResult::Ok);
    c.passos(3.0f);
    CHECK(c.perdeu(perto) > 20.0f);
    CHECK(c.perdeu(fundo) > 20.0f);
    CHECK(CombatSystem::hasStatus(*c.w.get(perto), "queimadura"));
    CHECK(c.perdeu(atras) == 0.0f);
    CHECK(c.perdeu(longe) == 0.0f);
    CHECK(c.w.get(neutro)->stats.vida == vida);
}

TEST_CASE("sopro: o dano só vem depois do preparo, e a recarga segura o próximo") {
    Cena c;
    const BreathDef& b = dados().montarias.find("dragao_rubro")->sopro;
    const EntityId m = c.mob({0, 0, 7});
    REQUIRE(c.cospe() == BreathResult::Ok);
    c.passos(b.preparo * 0.8f);
    CHECK(c.p().montaria.sopro.fase == BreathPhase::Preparo);
    CHECK(c.perdeu(m) == 0.0f);
    CHECK(c.cospe() == BreathResult::Ocupado);
    c.passos(b.duracao + b.preparo);
    CHECK(c.p().montaria.sopro.fase == BreathPhase::Nenhuma);
    const float um = c.perdeu(m);
    CHECK(um > 0.0f);
    CHECK(c.cospe() == BreathResult::Recarga);
    c.passos(b.recarga);
    CHECK(c.perdeu(m) == um);
    c.p().stats.energia = c.p().stats.energiaMax;
    CHECK(c.cospe() == BreathResult::Ok);
}

TEST_CASE("sopro: gasta 50 de energia, recarrega em 30 s e não sai sem energia") {
    Cena c;
    const BreathDef& b = dados().montarias.find("dragao_rubro")->sopro;
    CHECK(b.energia == 50.0f);
    CHECK(b.recarga == 30.0f);
    c.p().stats.energia = 49.0f;
    CHECK(c.cospe() == BreathResult::SemEnergia);
    CHECK(c.p().stats.energia == 49.0f);
    CHECK(c.p().montaria.sopro.recarga == 0.0f);
    c.p().stats.energia = 60.0f;
    CHECK(c.cospe() == BreathResult::Ok);
    CHECK(c.p().stats.energia == doctest::Approx(10.0f));
    CHECK(c.cospe() == BreathResult::Ocupado);
    CHECK(c.p().stats.energia == doctest::Approx(10.0f));
}

TEST_CASE("sopro: parede segura o fogo") {
    Cena c;
    AABB muro;
    muro.min = Vec3{-10, 0, 6};
    muro.max = Vec3{10, 8, 7};
    c.w.addCollider(muro);
    const EntityId m = c.mob({0, 0, 10});
    REQUIRE(c.cospe() == BreathResult::Ok);
    c.passos(1.5f);
    CHECK(c.p().montaria.sopro.espalha);
    CHECK(c.p().montaria.sopro.alcance < 6.0f);
    c.passos(2.0f);
    CHECK(c.perdeu(m) == 0.0f);
}

TEST_CASE("sopro: voando, atinge quem está no chão; o fogo se espalha onde bate") {
    Cena c;
    c.p().pos.y = 7.0f;
    c.p().montaria.voando = true;
    const EntityId m = c.mob({0, 0, 10});
    const EntityId lado = c.mob({2.2f, 0, 10});
    REQUIRE(c.cospe(normalize(Vec3{0, -0.6f, 1})) == BreathResult::Ok);
    c.passos(3.0f, normalize(Vec3{0, -0.6f, 1}));
    CHECK(c.perdeu(m) > 20.0f);
    CHECK(c.perdeu(lado) > 0.0f);
}

TEST_CASE("sopro: a mira puxa para o inimigo próximo e o pescoço não vira para trás") {
    Cena c;
    const BreathDef& b = dados().montarias.find("dragao_rubro")->sopro;
    c.mob({3, 0, 10});
    const Vec3 d = MountBreath::aim(c.w, c.combate, c.p(), b, kFrente);
    CHECK(d.x > 0.1f);
    const Vec3 tras = MountBreath::aim(c.w, c.combate, c.p(), b, Vec3{0.1f, 0, -1});
    CHECK(tras.z > 0.0f);
    CHECK(length(tras) == doctest::Approx(1.0f));
}

TEST_CASE("sopro: desmontar interrompe e não zera a recarga") {
    Cena c;
    const EntityId m = c.mob({0, 0, 7});
    REQUIRE(c.cospe() == BreathResult::Ok);
    REQUIRE(dismount(c.w, c.p(), true) == MountResult::Ok);
    c.passos(2.0f);
    CHECK(c.perdeu(m) == 0.0f);
    CHECK(c.p().montaria.sopro.fase == BreathPhase::Nenhuma);
    REQUIRE(mountUp(c.w, c.p(), *dados().montarias.find("dragao_rubro")) == MountResult::Ok);
    CHECK(c.cospe() == BreathResult::Recarga);
}

TEST_CASE("sopro inválido é recusado ao carregar") {
    MountDatabase db;
    std::string err;
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"montarias": [{"id": "x", "sopro": {"nome": "F", "dano": 5, "recarga": 1}}]})"), &err));
    CHECK(err.find("sopro") != std::string::npos);
}
