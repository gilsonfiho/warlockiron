// [chao] Saque caído no chão: espalhar, achar o mais perto, pegar e sumir.
#include <doctest/doctest.h>

#include "item/GroundLoot.hpp"
#include "item/Inventory.hpp"
#include "world/GameData.hpp"

using namespace warlock;

TEST_CASE("item no chão: cai perto do corpo, é achado no raio e sai ao ser pego") {
    GroundLoot chao;
    chao.reseed(42);
    const Vec3 corpo{10.0f, 0.0f, 5.0f};
    const uint32_t a = chao.drop("espada_neon", 1, corpo, 0.8f);
    const uint32_t b = chao.drop("sucata_cromo", 3, corpo, 0.8f);
    REQUIRE(chao.all().size() == 2);
    for (const GroundItem& g : chao.all()) CHECK(distanceXZ(g.pos, corpo) <= 0.8f + 1e-4f);
    CHECK(chao.nearest(Vec3{30.0f, 0.0f, 30.0f}, 1.6f) == nullptr);
    const GroundItem* perto = chao.nearest(corpo, 1.6f);
    REQUIRE(perto);
    CHECK((perto->id == a || perto->id == b));
    CHECK(chao.take(b, 2));
    CHECK(chao.find(b)->qtd == 1);  // pegou só parte (mochila cheia)
    CHECK(chao.take(b, 1));
    CHECK(chao.find(b) == nullptr);
    CHECK_FALSE(chao.take(b, 1));
}

TEST_CASE("item no chão some depois da duração; com 0 fica para sempre") {
    GroundLoot chao;
    chao.drop("nanomedkit", 1, Vec3{}, 0.0f);
    chao.update(100.0f, 0.0f);
    CHECK(chao.all().size() == 1);
    chao.update(50.0f, 120.0f);
    CHECK(chao.all().empty());
}

TEST_CASE("mesma semente, mesmas posições (determinístico)") {
    GroundLoot x, y;
    x.reseed(7);
    y.reseed(7);
    for (int i = 0; i < 5; ++i) {
        x.drop("fio_cobre", 1, Vec3{}, 1.0f);
        y.drop("fio_cobre", 1, Vec3{}, 1.0f);
    }
    for (size_t i = 0; i < 5; ++i) {
        CHECK(x.all()[i].pos.x == y.all()[i].pos.x);
        CHECK(x.all()[i].pos.z == y.all()[i].pos.z);
    }
}

TEST_CASE("itens.json traz raio de coleta e duração no chão") {
    GameData d;
    REQUIRE(d.loadAll(WARLOCK_TEST_ASSETS));
    CHECK(d.itens.config().raioColeta > 0.5f);
    CHECK(d.itens.config().duracaoChao > 0.0f);
}
