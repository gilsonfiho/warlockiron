#include <doctest/doctest.h>

#include <algorithm>

#include "world/Collision.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}
void simulate(World& w, float seconds) {
    const int steps = static_cast<int>(seconds * 60.0f);
    for (int i = 0; i < steps; ++i) w.update(1.0f / 60.0f);
}
} // namespace

TEST_CASE("Personagem herda ficha e facção da raça") {
    World w(1);
    w.setData(&data());
    const EntityId id = w.spawnCharacter("Thrain", "anao", EntityKind::Player, {});
    const Entity* e = w.get(id);
    REQUIRE(e);
    CHECK(w.playerId() == id);
    CHECK(e->faccaoId == "cla_forja");
    CHECK(e->altura == doctest::Approx(1.35f));
    CHECK(e->stats.vidaMax > 100.0f);
}

TEST_CASE("Movimento, corrida e consumo de energia") {
    World w(1);
    w.setData(&data());
    const EntityId id = w.spawnCharacter("Ana", "humano", EntityKind::Player, {});
    w.setInput(id, MoveInput{{0, 0, 1}, false, false});
    simulate(w, 1.0f);
    const float andou = w.get(id)->pos.z;
    CHECK(andou > 3.0f);
    CHECK(w.get(id)->yaw == doctest::Approx(0.0f).epsilon(0.01));

    const float energia = w.get(id)->stats.energia;
    w.setInput(id, MoveInput{{0, 0, 1}, true, false});
    simulate(w, 1.0f);
    CHECK(w.get(id)->pos.z - andou > andou);
    CHECK(w.get(id)->stats.energia < energia);
    CHECK(w.get(id)->correndo);
}

TEST_CASE("Pulo sobe e volta ao chão") {
    World w(1);
    w.setData(&data());
    const EntityId id = w.spawnCharacter("Lia", "elfo", EntityKind::Player, {});
    w.setInput(id, MoveInput{{}, false, true});
    simulate(w, 0.2f);
    CHECK(w.get(id)->pos.y > 0.5f);
    CHECK_FALSE(w.get(id)->noChao);
    simulate(w, 2.0f);
    CHECK(w.get(id)->pos.y == doctest::Approx(0.0f));
    CHECK(w.get(id)->noChao);
}

TEST_CASE("Colisão impede atravessar prédios") {
    World w(1);
    w.setData(&data());
    w.addCollider(AABB{{-5, 0, 3}, {5, 20, 6}});
    const EntityId id = w.spawnCharacter("Orgrim", "orc", EntityKind::Player, {});
    w.setInput(id, MoveInput{{0, 0, 1}, true, false});
    simulate(w, 3.0f);
    const Entity* e = w.get(id);
    CHECK(e->pos.z <= 3.0f - e->raio + 0.01f);
}

TEST_CASE("Círculo contra caixa e raycast") {
    Vec3 c{0, 0, 0.9f};
    CHECK(resolveCircleAABB(c, 0.5f, AABB{{-1, 0, 1}, {1, 2, 2}}));
    CHECK(c.z == doctest::Approx(0.5f));
    World w;
    w.addCollider(AABB{{-1, 0, 4}, {1, 3, 6}});
    CHECK(w.raycast({0, 1, 0}, {0, 1, 10}) == doctest::Approx(0.4f));
    CHECK(w.raycast({0, 5, 0}, {0, 5, 10}) > 1.0f);
}

TEST_CASE("Limites do mundo seguram o jogador") {
    World w;
    w.setBounds(AABB{{-10, 0, -10}, {10, 50, 10}});
    Entity e;
    e.kind = EntityKind::Player;
    const EntityId id = w.spawn(e);
    w.setInput(id, MoveInput{{1, 0, 0}, false, false});
    simulate(w, 10.0f);
    CHECK(w.get(id)->pos.x <= 10.0f);
}

TEST_CASE("Sensação: arranque, frenagem e altura do pulo") {
    World w(1);
    w.setData(&data());
    const EntityId id = w.spawnCharacter("Ana", "humano", EntityKind::Player, {});
    const float vMax = w.get(id)->velocidade;
    w.setInput(id, MoveInput{{0, 0, 1}, false, false});
    simulate(w, 0.1f);
    const float v01 = w.get(id)->velocidadeAtual;
    CHECK(v01 > 0.3f * vMax);   // responde rápido
    CHECK(v01 < vMax);          // mas não é instantâneo
    simulate(w, 0.5f);
    CHECK(w.get(id)->velocidadeAtual == doctest::Approx(vMax));

    w.setInput(id, MoveInput{});
    simulate(w, 0.25f);
    CHECK(w.get(id)->velocidadeAtual == doctest::Approx(0.0f));

    // Altura máxima do pulo entre 0.6 m e 1.1 m.
    w.setInput(id, MoveInput{{}, false, true});
    float maxY = 0.0f;
    for (int i = 0; i < 90; ++i) {
        w.update(1.0f / 60.0f);
        maxY = std::max(maxY, w.get(id)->pos.y);
    }
    CHECK(maxY > 0.6f);
    CHECK(maxY < 1.1f);
    CHECK(w.get(id)->noChao);
}

TEST_CASE("[#59] Calçada elevada: pés ficam sobre o piso, sobe e desce o meio-fio") {
    World w(1);
    w.setData(&data());
    w.addFloor(AABB{{0.0f, 0.0f, 2.0f}, {10.0f, 0.15f, 6.0f}});
    CHECK(w.groundHeight(Vec3{5.0f, 0.0f, 0.0f}) == doctest::Approx(0.0f));
    CHECK(w.groundHeight(Vec3{5.0f, 0.0f, 4.0f}) == doctest::Approx(0.15f));

    const EntityId id = w.spawnCharacter("Ana", "humano", EntityKind::Player, {5.0f, 0.0f, 0.0f});
    w.setInput(id, MoveInput{{0, 0, 1}, false, false});
    // anda da rua até o meio da calçada
    for (int i = 0; i < 60 && w.get(id)->pos.z < 4.0f; ++i) w.update(1.0f / 60.0f);
    const Entity* e = w.get(id);
    REQUIRE(e->pos.z >= 2.0f);
    CHECK(e->pos.y == doctest::Approx(0.15f));
    CHECK(e->noChao);

    // segue em frente e desce para a rua sem virar "pulo"
    bool sempreNoChao = true;
    for (int i = 0; i < 120 && w.get(id)->pos.z < 7.0f; ++i) {
        w.update(1.0f / 60.0f);
        sempreNoChao = sempreNoChao && w.get(id)->noChao;
    }
    CHECK(sempreNoChao);
    CHECK(w.get(id)->pos.z > 6.0f);
    CHECK(w.get(id)->pos.y == doctest::Approx(0.0f));
}

TEST_CASE("[#59] Pulo na calçada volta para a altura do piso") {
    World w(1);
    w.setData(&data());
    w.addFloor(AABB{{-5.0f, 0.0f, -5.0f}, {5.0f, 0.15f, 5.0f}});
    const EntityId id = w.spawnCharacter("Lia", "elfo", EntityKind::Player, {});
    simulate(w, 0.1f);
    CHECK(w.get(id)->pos.y == doctest::Approx(0.15f));
    w.setInput(id, MoveInput{{}, false, true});
    simulate(w, 0.2f);
    CHECK_FALSE(w.get(id)->noChao);
    w.setInput(id, MoveInput{});
    simulate(w, 1.0f);
    CHECK(w.get(id)->noChao);
    CHECK(w.get(id)->pos.y == doctest::Approx(0.15f));
}
