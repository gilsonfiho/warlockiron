// [#127] Jogador e mobs não se atravessam nem ficam presos um no outro.
#include <doctest/doctest.h>

#include <cmath>

#include "combat/CombatSystem.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
constexpr float kDt = 1.0f / 60.0f;
constexpr float kFolga = 0.05f;  // sobreposição que o olho não percebe

GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

struct Luta {
    World world{7};
    NpcSystem npcs{7};
    CombatSystem combat;
    MobSystem mobs{7};
    EntityId jogador = kInvalidEntity;

    explicit Luta(const Vec3& pos = {}) {
        world.setData(&data());
        npcs.setCombat(&combat);
        mobs.setData(&data().mobs, &data().drops);
        jogador = world.spawnCharacter("Ana", "humano", EntityKind::Player, pos);
        p().combate.invulneravel = true;
    }
    Entity& p() { return *world.get(jogador); }
    // Mob parado e pacífico, salvo se `agressivo`.
    EntityId mob(const std::string& id, const Vec3& pos, bool agressivo = false) {
        MobDef d = *data().mobs.find(id);
        d.agressivo = agressivo;
        if (!agressivo) d.comportamento = NpcBehavior::Parado;
        return mobs.spawnMob(world, npcs, d, pos);
    }
    void passo() {
        npcs.update(world, kDt);
        combat.update(world, kDt);
        world.update(kDt);
    }
    void anda(const Vec3& dir, float segundos, bool correr = false) {
        for (int i = 0; i < static_cast<int>(segundos * 60.0f); ++i) {
            world.setInput(jogador, MoveInput{dir, correr, false});
            passo();
        }
    }
    float sobreposicao(EntityId m) {
        const Entity& e = *world.get(m);
        return p().raio + e.raio - distanceXZ(p().pos, e.pos);
    }
};
} // namespace

TEST_CASE("[#127] correr contra um mob não o atravessa") {
    for (const char* id : {"mutante_ferrugem", "lobo_de_guerra", "gosma_runica", "golem_de_rocha"}) {
        INFO("mob " << id);
        Luta l({0, 0, -3});
        const EntityId m = l.mob(id, {});
        float pior = -1.0f;
        for (int i = 0; i < 180; ++i) {
            l.world.setInput(l.jogador, MoveInput{{0, 0, 1}, true, false});
            l.passo();
            pior = std::max(pior, l.sobreposicao(m));
        }
        CHECK(pior < kFolga);
        CHECK(l.p().pos.z < l.world.get(m)->pos.z);
    }
}

TEST_CASE("[#127] mob que persegue ou investe para no corpo do jogador") {
    for (const char* id : {"lobo_de_guerra", "capitao_orc_renegado", "gargula_de_pedra", "troll_da_montanha"}) {
        INFO("mob " << id);
        Luta l;
        const EntityId m = l.mob(id, {0, 0, 5}, true);
        float pior = -1.0f;
        for (int i = 0; i < 600; ++i) {
            l.passo();
            pior = std::max(pior, l.sobreposicao(m));
        }
        CHECK(pior < kFolga);
        CHECK(l.world.get(m)->combate.golpes > 0);  // a colisão não tira o mob do alcance
        CHECK(l.p().combate.danos == 0);
        CHECK(lengthXZ(l.p().pos) < 0.2f);  // o mob não arrasta o jogador parado
    }
}

TEST_CASE("[#127] quem começa dentro do mob sai sozinho, sem salto") {
    for (const Vec3 inicio : {Vec3{0, 0, 0}, Vec3{0.1f, 0, 0.05f}}) {
        Luta l(inicio);
        const EntityId m = l.mob("mutante_ferrugem", {});
        for (int i = 0; i < 60; ++i) {
            const Vec3 antes = l.p().pos;
            l.passo();
            CHECK(distanceXZ(antes, l.p().pos) < 0.1f);
        }
        CHECK(l.sobreposicao(m) < kFolga);
    }
}

TEST_CASE("[#127] encurralado na parede: não entra no mob nem na parede, e sai de lado") {
    Luta l({0, 0, -0.5f});
    l.world.addCollider(AABB{{-10, 0, -2}, {10, 4, -1}});  // parede atrás do jogador
    const EntityId m = l.mob("mutante_ferrugem", {0, 0, 0.1f});
    l.anda({0, 0, 1}, 1.0f, true);
    CHECK(l.sobreposicao(m) < kFolga);
    CHECK(l.p().pos.z >= -1.0f + l.p().raio - 0.01f);
    l.anda({1, 0, 0}, 1.5f);
    CHECK(l.p().pos.x > 2.0f);
}

TEST_CASE("[#127] cercado por quatro mobs, o jogador abre caminho") {
    Luta l;
    for (const Vec3 pos : {Vec3{0.65f, 0, 0}, Vec3{-0.65f, 0, 0}, Vec3{0, 0, 0.65f}, Vec3{0, 0, -0.65f}}) {
        l.mob("bandido_das_estepes", pos);
    }
    l.anda({0.7071f, 0, 0.7071f}, 4.0f);
    CHECK(lengthXZ(l.p().pos) > 2.0f);
}

TEST_CASE("[#127] mob morto e NPC amigo não bloqueiam; montado também colide") {
    Luta l({0, 0, -2});
    const EntityId m = l.mob("mutante_ferrugem", {});
    l.world.get(m)->combate.vivo = false;
    l.anda({0, 0, 1}, 2.0f);
    CHECK(l.p().pos.z > 1.0f);

    Luta n({0, 0, -2});
    n.world.spawnCharacter("Bia", "humano", EntityKind::Npc, {});
    n.anda({0, 0, 1}, 2.0f);
    CHECK(n.p().pos.z > 1.0f);

    Luta c({0, 0, -6});
    const EntityId alvo = c.mob("golem_de_rocha", {});
    c.p().progresso.nivel = 10;
    REQUIRE(mountUp(c.world, c.p(), *data().montarias.find("cavalo_baio")) == MountResult::Ok);
    c.anda({0, 0, 1}, 2.0f, true);
    CHECK(c.p().montaria.ativa());
    CHECK(c.sobreposicao(alvo) < kFolga);
    CHECK(c.p().pos.z < c.world.get(alvo)->pos.z);
}
