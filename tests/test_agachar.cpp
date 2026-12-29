// [#168] Ctrl no chão agacha o personagem; soltar levanta.
#include <doctest/doctest.h>

#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {

const GameData& dados() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(loaded);
    return d;
}

void passos(World& w, EntityId id, const MoveInput& in, int n) {
    for (int i = 0; i < n; ++i) {
        w.setInput(id, in);
        w.update(1.0f / 60.0f);
    }
}

} // namespace

TEST_CASE("agachar: segurar Ctrl agacha toda raça, anda devagar sem correr e soltar levanta") {
    for (const RaceDef& raca : dados().racas.all()) {
        CAPTURE(raca.id);
        World w;
        w.setData(&dados());
        const EntityId id = w.spawnCharacter("Teste", raca.id, EntityKind::Player, Vec3{});
        MoveInput in;
        in.direcao = {0.0f, 0.0f, 1.0f};
        in.correr = true;
        in.descer = true;
        passos(w, id, in, 90);
        const Entity* e = w.get(id);
        CHECK(e->agachado);
        CHECK_FALSE(e->correndo);
        CHECK(e->velocidadeAtual == doctest::Approx(e->velocidade * w.physics().fatorAgachado));

        in.descer = false;
        passos(w, id, in, 90);
        CHECK_FALSE(w.get(id)->agachado);
        CHECK(w.get(id)->velocidadeAtual > w.get(id)->velocidade);
    }
}

TEST_CASE("agachar: pular levanta, no ar não agacha e ao pousar com Ctrl volta a agachar") {
    World w;
    w.setData(&dados());
    const EntityId id = w.spawnCharacter("Teste", "humano", EntityKind::Player, Vec3{});
    MoveInput in;
    in.descer = true;
    passos(w, id, in, 2);
    in.pular = true;
    passos(w, id, in, 1);
    CHECK_FALSE(w.get(id)->agachado);
    in.pular = false;
    passos(w, id, in, 5);
    CHECK_FALSE(w.get(id)->noChao);
    CHECK_FALSE(w.get(id)->agachado);
    passos(w, id, in, 90);
    CHECK(w.get(id)->agachado);
}
