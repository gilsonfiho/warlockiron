// [#124] Tiro com projétil: o arco puxa, solta e a flecha leva o dano até o alvo.
#include <doctest/doctest.h>

#include <string>

#include "combat/CombatSystem.hpp"
#include "item/Inventory.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
constexpr float kDt = 1.0f / 60.0f;

GameData& dados() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

struct Estande {
    World w{124};
    CombatSystem c;
    EntityId pid = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    int disparos = 0;
    int acertos = 0;
    explicit Estande(float distancia = 10.0f, const char* item = "arco_fibra_optica") {
        w.setData(&dados());
        pid = w.spawnCharacter("Ilmare", "elfo", EntityKind::Player, Vec3{0, 0, 0}, 0.0f);
        alvo = inimigo(Vec3{0, 0, distancia});
        empunhar(item);
    }
    EntityId inimigo(const Vec3& pos) {
        const EntityId id = w.spawnCharacter("Sucata", "orc", EntityKind::Npc, pos, kPi, "horda_ferrugem");
        Entity* e = w.get(id);
        e->mobId = "alvo";  // mob: sempre hostil
        e->stats.vida = e->stats.vidaMax = 1e6f;
        return id;
    }
    Entity& p() { return *w.get(pid); }
    Entity& e(EntityId id) { return *w.get(id); }
    float perdida(EntityId id) { return e(id).stats.vidaMax - e(id).stats.vida; }
    void empunhar(const char* item) {
        const ItemDef* d = dados().itens.find(item);
        REQUIRE(d);
        p().combate.arma = d->armaCombate;
        p().empunhada = d->visual;
    }
    bool atira(float mira = 0.0f, AttackInput in = AttackInput::Leve) {
        bool golpeou = false;
        CHECK(c.attack(w, pid, &mira, &golpeou, in) == kInvalidEntity);
        return golpeou;
    }
    void passa(float s) {
        for (float t = 0.0f; t < s; t += kDt) {
            c.update(w, kDt);
            for (const CombatEvent& ev : c.takeEvents()) {
                disparos += ev.tipo == CombatEventType::Disparo ? 1 : 0;
                acertos += ev.tipo == CombatEventType::Acerto && ev.golpe == "Tiro" ? 1 : 0;
            }
        }
    }
};
} // namespace

TEST_CASE("[#124] arco: puxa a corda, solta e o dano só chega com a flecha") {
    Estande s;
    REQUIRE(s.atira());
    CHECK(s.p().combate.faltaSoltar > 0.2f);
    CHECK(s.p().combate.faltaSoltar < s.p().combate.recarga);  // solta antes de poder atirar de novo
    CHECK(s.c.projectiles().empty());
    s.passa(s.p().combate.faltaSoltar + 2.0f * kDt);
    CHECK(s.disparos == 1);
    REQUIRE(s.c.projectiles().size() == 1);
    CHECK(s.perdida(s.alvo) == 0.0f);  // ainda voando
    s.passa(0.4f);
    CHECK(s.acertos == 1);
    CHECK(s.perdida(s.alvo) > 0.0f);
    REQUIRE(s.c.projectiles().size() == 1);
    CHECK(s.c.projectiles()[0].cravado);
    s.passa(2.0f);
    CHECK(s.c.projectiles().empty());
    CHECK(s.acertos == 1);  // cravada não fere de novo
}

TEST_CASE("[#124] a flecha segue o alvo que anda e acerta quem entra na frente") {
    Estande s(12.0f);
    s.atira();
    s.passa(s.p().combate.faltaSoltar + 2.0f * kDt);
    for (int i = 0; i < 40; ++i) {
        s.e(s.alvo).pos.x += 5.0f * kDt;
        s.passa(kDt * 0.5f);
    }
    CHECK(s.acertos == 1);

    Estande f(12.0f);
    f.atira();
    f.passa(f.p().combate.faltaSoltar + 2.0f * kDt);
    const EntityId escudo = f.inimigo(Vec3{0, 0, 6.0f});
    f.passa(0.5f);
    CHECK(f.perdida(escudo) > 0.0f);
    CHECK(f.perdida(f.alvo) == 0.0f);
}

TEST_CASE("[#124] parede para a flecha; sem alvo ela voa e some") {
    Estande s(10.0f);
    s.atira();
    s.passa(s.p().combate.faltaSoltar + 2.0f * kDt);
    s.w.addCollider(AABB{{-3.0f, 0.0f, 6.0f}, {3.0f, 4.0f, 6.5f}});
    s.passa(0.6f);
    CHECK(s.perdida(s.alvo) == 0.0f);
    REQUIRE(s.c.projectiles().size() == 1);
    CHECK(s.c.projectiles()[0].cravado);
    CHECK(s.c.projectiles()[0].pos.z == doctest::Approx(6.0f).epsilon(0.01));

    Estande v(10.0f);
    v.atira(kPi);  // de costas para o alvo
    v.passa(1.0f);
    CHECK(v.disparos == 1);
    CHECK(v.perdida(v.alvo) == 0.0f);
    v.passa(5.0f);
    CHECK(v.c.projectiles().empty());
}

TEST_CASE("[#124] atordoado, morto ou com outra arma, o tiro não sai") {
    Estande a;
    a.atira();
    a.p().combate.atordoado = 0.5f;
    a.passa(1.0f);
    CHECK(a.disparos == 0);
    CHECK(a.p().combate.faltaSoltar == 0.0f);

    Estande b;
    b.atira();
    b.empunhar("espada_neon");
    b.passa(1.0f);
    CHECK(b.disparos == 0);

    Estande d;
    d.atira();
    d.c.clearProjectiles();  // troca de mundo
    d.passa(1.0f);
    CHECK(d.disparos == 0);
}

TEST_CASE("[#124] trocar de arma com a flecha no ar não muda o dano dela") {
    Estande s, t;
    for (Estande* e : {&s, &t}) {
        e->p().combate.critico = 0.0f;
        e->atira();
        e->passa(e->p().combate.faltaSoltar + 2.0f * kDt);
    }
    t.empunhar("clava_quebra_montes");
    s.passa(0.35f);
    t.passa(0.35f);
    CHECK(s.perdida(s.alvo) > 0.0f);
    // o dreno e outros efeitos não tiram vida; o golpe é o mesmo
    CHECK(t.perdida(t.alvo) == doctest::Approx(s.perdida(s.alvo)));
}

TEST_CASE("[#124] acerta em toda distância do alcance, com o arco e a besta, no leve e no forte") {
    for (const char* item : {"arco_fibra_optica", "besta_cristal"}) {
        const WeaponDef* w = dados().combate.find(dados().itens.find(item)->armaCombate);
        REQUIRE(w);
        REQUIRE(w->projetil.ativo());
        for (AttackInput in : {AttackInput::Leve, AttackInput::Forte}) {
            for (float d : {0.6f, 1.5f, 5.0f, w->alcance}) {
                Estande s(d, item);
                REQUIRE(s.atira(0.0f, in));
                s.passa(1.6f);
                CHECK_MESSAGE(s.perdida(s.alvo) > 0.0f, item << " a " << d << " m");
            }
        }
    }
}
