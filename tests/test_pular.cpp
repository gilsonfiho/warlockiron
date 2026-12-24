// [#128] Pular e ficar em cima de objetos, e pousar o dragão nos prédios.
#include <doctest/doctest.h>

#include "city/CityGenerator.hpp"
#include "mount/Mount.hpp"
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

constexpr float kDt = 1.0f / 60.0f;

// Anda para +Z (com um pulo no começo) por 'segundos' e solta.
void pularPara(World& w, EntityId id, float segundos) {
    MoveInput in;
    in.direcao = {0.0f, 0.0f, 1.0f};
    in.pular = true;
    w.setInput(id, in);
    for (float t = 0.0f; t < segundos; t += kDt) {
        w.update(kDt);
        in.pular = false;
        w.setInput(id, in);
    }
    w.setInput(id, MoveInput{});
    for (int i = 0; i < 120; ++i) w.update(kDt);
}

EntityId humano(World& w, const Vec3& pos) {
    return w.spawnCharacter("Teste", "humano", EntityKind::Player, pos);
}

} // namespace

TEST_CASE("pulo: sobe numa caixa e fica em cima; alto demais continua parede") {
    for (const float altura : {0.45f, 1.1f, 1.45f, 2.6f}) {
        CAPTURE(altura);
        World w;
        w.setData(&dados());
        w.addCollider(AABB{{-2.0f, 0.0f, 1.0f}, {2.0f, altura, 9.0f}});
        const EntityId id = humano(w, Vec3{});
        pularPara(w, id, 0.9f);
        const Entity* e = w.get(id);
        if (altura < 2.0f) {
            CHECK(e->pos.y == doctest::Approx(altura));
            CHECK(e->pos.z > 1.0f);
            CHECK(e->noChao);
        } else {
            CHECK(e->pos.y == doctest::Approx(0.0f));
            CHECK(e->pos.z < 1.0f);
        }
    }
}

TEST_CASE("pulo: andar para fora do topo cai no chão") {
    World w;
    w.setData(&dados());
    w.addCollider(AABB{{-1.0f, 0.0f, -1.0f}, {1.0f, 1.2f, 1.0f}});
    const EntityId id = humano(w, {0.0f, 1.2f, 0.0f});
    for (int i = 0; i < 30; ++i) w.update(kDt);
    CHECK(w.get(id)->pos.y == doctest::Approx(1.2f));
    MoveInput in;
    in.direcao = {0.0f, 0.0f, 1.0f};
    w.setInput(id, in);
    for (int i = 0; i < 90; ++i) w.update(kDt);
    CHECK(w.get(id)->pos.y == doctest::Approx(0.0f));
}

TEST_CASE("pulo: dá para subir num veículo") {
    World w;
    w.setData(&dados());
    w.supports().push_back({Vec3{0.0f, 0.0f, 3.0f}, 0.0f, 1.0f, 2.2f, 1.3f});
    const EntityId id = humano(w, Vec3{});
    pularPara(w, id, 0.6f);
    CHECK(w.get(id)->pos.y == doctest::Approx(1.3f));
}

TEST_CASE("dragão: pousa em cima do prédio, desmonta e anda no telhado") {
    World w;
    w.setData(&dados());
    w.addCollider(AABB{{-10.0f, 0.0f, -10.0f}, {10.0f, 20.0f, 10.0f}});
    const EntityId id = humano(w, {0.0f, 30.0f, 0.0f});
    Entity& e = *w.get(id);
    e.noChao = true;
    e.progresso.nivel = 50;
    const MountDef* dragao = dados().montarias.find("dragao_rubro");
    REQUIRE(dragao);
    REQUIRE(mountUp(w, e, *dragao) == MountResult::Ok);
    CHECK(dismount(w, e) == MountResult::NoAr);
    MoveInput in;
    in.descer = true;
    for (int i = 0; i < 600; ++i) {
        w.setInput(id, in);
        w.update(kDt);
    }
    CHECK(w.get(id)->pos.y == doctest::Approx(20.0f));
    CHECK_FALSE(w.get(id)->montaria.voando);
    CHECK(dismount(w, *w.get(id)) == MountResult::Ok);
    for (int i = 0; i < 30; ++i) w.update(kDt);
    CHECK(w.get(id)->pos.y == doctest::Approx(20.0f));
}

TEST_CASE("telhados: medidos na malha, dentro da caixa do prédio") {
    const CityDefs& d = dados().cidade;
    const CityLayout cidade = generateCity(d.mundo.seed, d);
    int comRelevo = 0;
    for (const Placement& p : cidade.instancias) {
        if (p.relevo.empty()) continue;
        ++comRelevo;
        for (const AABB& a : p.relevo) {
            CHECK(a.max.y <= p.colisao.max.y + 0.1f);  // min/max do catálogo são arredondados
            CHECK(a.min.x >= p.colisao.min.x - 0.05f);
            CHECK(a.max.x <= p.colisao.max.x + 0.05f);
        }
    }
    CHECK(comRelevo > 0);
    CHECK(cidade.colliders().size() > static_cast<size_t>(comRelevo));
}
