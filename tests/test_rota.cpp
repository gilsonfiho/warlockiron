// [rota] Caminho até o ponto marcado no mapa (#190).
#include <doctest/doctest.h>

#include "city/CityGenerator.hpp"
#include "route/Route.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

// Mapa 100 x 100 com uma parede no meio, aberta só no alto (z > 30).
CityLayout comParede() {
    CityLayout l;
    l.limites = AABB{{-50, 0, -50}, {50, 40, 50}};
    Placement p;
    p.colide = true;
    p.colisao = AABB{{-2, 0, -50}, {2, 10, 30}};
    l.instancias.push_back(p);
    return l;
}

bool livre(const RouteGrid& g, const std::vector<Vec3>& r) {
    for (size_t i = 1; i < r.size(); ++i) {
        for (int k = 0; k <= 100; ++k) {
            const float t = static_cast<float>(k) / 100.0f;
            const Vec3 p = r[i - 1] + (r[i] - r[i - 1]) * t;
            if (g.blocked(p)) {
                MESSAGE("bloqueado em " << p.x << ", " << p.z << " no trecho " << i << " de " << r.size() - 1);
                return false;
            }
        }
    }
    return true;
}

// Todo trecho anda só em X ou só em Z: as curvas são de 90 graus.
bool reto(const std::vector<Vec3>& r) {
    for (size_t i = 1; i < r.size(); ++i) {
        if (std::abs(r[i].x - r[i - 1].x) > 1e-3f && std::abs(r[i].z - r[i - 1].z) > 1e-3f) return false;
    }
    return true;
}

} // namespace

TEST_CASE("rota: desvia do obstáculo e termina no destino") {
    RouteGrid g;
    g.build(comParede());
    const Vec3 de{-30, 0, 0}, ate{30, 0, 0};
    const auto r = g.find(de, ate);
    REQUIRE(r.size() >= 3);
    CHECK(r.front().x == doctest::Approx(de.x));
    CHECK(r.back().x == doctest::Approx(ate.x));
    CHECK(livre(g, r));
    CHECK(reto(r));
    CHECK(routeLength(r) > 80.0f);
    CHECK(routeLength(r) < 150.0f);
}

TEST_CASE("rota: em campo aberto é um L") {
    RouteGrid g;
    g.build(comParede());
    const auto r = g.find({10, 0, -40}, {40, 0, -10});
    REQUIRE(r.size() >= 2);
    CHECK(reto(r));
    CHECK(routeLength(r) == doctest::Approx(60.0f).epsilon(0.02));
}

TEST_CASE("rota: destino dentro do obstáculo para na beirada livre") {
    RouteGrid g;
    g.build(comParede());
    const auto r = g.find({-30, 0, 0}, {0, 0, 0});
    REQUIRE(!r.empty());
    CHECK_FALSE(g.blocked(r.back()));
    CHECK(distanceXZ(r.back(), Vec3{0, 0, 0}) < 5.0f);
}

TEST_CASE("rota: prefere a rua ao atalho por fora") {
    CityLayout l;
    l.limites = AABB{{-50, 0, -50}, {50, 40, 50}};
    Street a, b;  // um L: rua ao longo de X embaixo e ao longo de Z à direita
    a.area = {-46, -46, 46, -34};
    b.area = {34, -46, 46, 46};
    l.ruas = {a, b};
    RouteGrid g;
    g.build(l);
    const auto r = g.find({-40, 0, -40}, {40, 0, 40});
    REQUIRE(r.size() >= 3);
    bool passaNoCanto = false;
    for (const Vec3& p : r) passaNoCanto = passaNoCanto || (p.x > 30 && p.z < -30);
    CHECK(passaNoCanto);
}

TEST_CASE("rota: atravessa o Nexo de verdade sem cruzar parede") {
    GameData d;
    REQUIRE(d.loadAll(WARLOCK_TEST_ASSETS));
    const CityLayout cidade = generateCity(d.cidade.mundo.seed, d.cidade);
    RouteGrid g;
    g.build(cidade);
    const Vec3 de = cidade.spawnPoint();
    for (const Vec3 ate : {Vec3{-150, 0, -150}, Vec3{150, 0, 150}, Vec3{-150, 0, 150}, Vec3{150, 0, -150}}) {
        const auto r = g.find(de, ate);
        REQUIRE(r.size() >= 2);
        CHECK(livre(g, r));
        CHECK(reto(r));
        CHECK(distanceXZ(r.back(), ate) < 30.0f);
        CHECK(routeLength(r) < 2.0f * distanceXZ(de, ate) + 50.0f);
    }
}
