#include <initializer_list>
#include <doctest/doctest.h>

#include <set>

#include "city/CityGenerator.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
const GameData& cityData() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

bool overlapsXZ(const AABB& b, const RectXZ& r) {
    // Tolerância de 1 cm para caixas que só encostam na borda.
    return b.min.x < r.x1 - 0.01f && b.max.x > r.x0 + 0.01f && b.min.z < r.z1 - 0.01f &&
           b.max.z > r.z0 + 0.01f;
}
} // namespace

TEST_CASE("Dados da cidade carregam os três distritos e o catálogo") {
    const CityDefs& c = cityData().cidade;
    REQUIRE(c.distritos.size() >= 3);
    for (const char* id : {"centro_neon", "zona_industrial", "bosque_sintetico"}) {
        const District* d = c.findDistrict(id);
        REQUIRE(d);
        CHECK_FALSE(d->nome.empty());
        CHECK_FALSE(d->neon.empty());
        CHECK_FALSE(d->letreiros.textos.empty());
        for (const auto& w : d->predios) CHECK_MESSAGE(c.findModel(w.id), w.id);
        for (const auto& w : d->propsCalcada) CHECK_MESSAGE(c.findModel(w.id), w.id);
        for (const auto& w : d->propsLote) CHECK_MESSAGE(c.findModel(w.id), w.id);
        for (const auto& w : d->arvores) CHECK_MESSAGE(c.findModel(w.id), w.id);
        for (const auto& w : d->carros) CHECK_MESSAGE(c.findModel(w.id), w.id);
        if (!d->poste.empty()) CHECK_MESSAGE(c.findModel(d->poste), d->poste);
    }
    CHECK(c.findDistrict("centro_neon")->nome == "Centro Neon");
    CHECK(c.findDistrict("bosque_sintetico")->nome == "Bosque Sintético");
    CHECK(c.mundo.seed != 0);
}

TEST_CASE("Cor hexadecimal") {
    Rgb c;
    CHECK(parseHexColor("#ff2bd6", c));
    CHECK(c == Rgb{255, 43, 214});
    CHECK_FALSE(parseHexColor("#zz0000", c));
    CHECK_FALSE(parseHexColor("#fff", c));
}

TEST_CASE("Mesmo seed gera a mesma cidade") {
    const CityDefs& defs = cityData().cidade;
    const CityLayout a = generateCity(42, defs);
    const CityLayout b = generateCity(42, defs);
    REQUIRE(a.instancias.size() == b.instancias.size());
    REQUIRE(a.letreiros.size() == b.letreiros.size());
    REQUIRE(a.luzes.size() == b.luzes.size());
    for (size_t i = 0; i < a.instancias.size(); ++i) {
        CHECK(a.instancias[i].modelo == b.instancias[i].modelo);
        CHECK(a.instancias[i].pos == b.instancias[i].pos);
        CHECK(a.instancias[i].yaw == b.instancias[i].yaw);
    }
    for (size_t i = 0; i < a.letreiros.size(); ++i) {
        CHECK(a.letreiros[i].texto == b.letreiros[i].texto);
        CHECK(a.letreiros[i].pos == b.letreiros[i].pos);
    }
    for (size_t i = 0; i < a.quarteiroes.size(); ++i) {
        CHECK(a.quarteiroes[i].distrito == b.quarteiroes[i].distrito);
    }

    // Outro seed muda a cidade.
    const CityLayout c = generateCity(43, defs);
    bool diferente = c.instancias.size() != a.instancias.size();
    for (size_t i = 0; !diferente && i < a.instancias.size(); ++i) {
        diferente = a.instancias[i].modelo != c.instancias[i].modelo ||
                    a.instancias[i].pos != c.instancias[i].pos;
    }
    CHECK(diferente);
}

TEST_CASE("Os três distritos aparecem com prédios, letreiros e luzes") {
    const CityDefs& defs = cityData().cidade;
    for (uint64_t seed : std::initializer_list<uint64_t>{1, 7, 2026, defs.mundo.seed}) {
        const CityLayout city = generateCity(seed, defs);
        std::set<std::string> distritos;
        for (const Block& b : city.quarteiroes) distritos.insert(city.distritos[static_cast<size_t>(b.distrito)].id);
        CHECK(distritos.count("centro_neon") == 1);
        CHECK(distritos.count("zona_industrial") == 1);
        CHECK(distritos.count("bosque_sintetico") == 1);

        int predios = 0;
        int arvores = 0;
        for (const Placement& p : city.instancias) {
            if (p.tipo == PlacementKind::Predio) ++predios;
            if (p.modelo.rfind("tree_", 0) == 0) ++arvores;
        }
        CHECK(predios > 40);
        CHECK(arvores > 20);
        CHECK(city.letreiros.size() > 20);
        CHECK(city.luzes.size() > 100);
    }
}

TEST_CASE("districtAt responde pelo quarteirão sob o ponto") {
    const CityLayout city = generateCity(5, cityData().cidade);
    for (const Block& b : city.quarteiroes) {
        const District* d = city.districtAt(b.calcada.center());
        REQUIRE(d);
        CHECK(d->id == city.distritos[static_cast<size_t>(b.distrito)].id);
    }
    // Fora do mapa cai no quarteirão mais próximo, nunca nulo.
    CHECK(city.districtAt({1e4f, 0, 1e4f}) != nullptr);
}

TEST_CASE("Spawn e pontos andáveis ficam livres de colisão e dentro do mapa") {
    const CityDefs& defs = cityData().cidade;
    const CityLayout city = generateCity(defs.mundo.seed, defs);
    const Vec3 spawn = city.spawnPoint();
    CHECK(city.isFree(spawn, 0.6f));
    REQUIRE(city.districtAt(spawn));
    CHECK(city.districtAt(spawn)->id == "centro_neon");

    Random rng(99);
    for (const char* id : {"centro_neon", "zona_industrial", "bosque_sintetico"}) {
        for (int i = 0; i < 50; ++i) {
            const Vec3 p = city.randomWalkablePoint(id, rng);
            CHECK(city.isFree(p, 0.6f));
            CHECK(city.bounds().containsXZ(p));
            REQUIRE(city.districtAt(p));
            CHECK(city.districtAt(p)->id == id);
        }
    }

    // O mundo aceita os colliders e o jogador nasce sem ser empurrado.
    World w(defs.mundo.seed);
    city.applyTo(w);
    CHECK(w.colliders().size() == city.colliders().size());
    Entity e;
    e.kind = EntityKind::Player;
    e.pos = spawn;
    const EntityId id = w.spawn(e);
    for (int i = 0; i < 30; ++i) w.update(1.0f / 60.0f);
    CHECK(distanceXZ(w.get(id)->pos, spawn) < 0.01f);
}

TEST_CASE("Colliders não invadem as pistas nem os cruzamentos") {
    const CityDefs& defs = cityData().cidade;
    for (uint64_t seed : std::initializer_list<uint64_t>{3, 11, defs.mundo.seed}) {
        const CityLayout city = generateCity(seed, defs);
        const std::vector<AABB> cols = city.colliders();
        REQUIRE_FALSE(cols.empty());
        int invasoes = 0;
        for (const AABB& c : cols) {
            for (const Street& s : city.ruas) {
                if (overlapsXZ(c, s.rolamento)) ++invasoes;
            }
            for (const RectXZ& x : city.cruzamentos) {
                if (overlapsXZ(c, x)) ++invasoes;
            }
            CHECK(city.bounds().containsXZ(c.center()));
        }
        CHECK(invasoes == 0);
    }
}

TEST_CASE("Prédios não se sobrepõem e cabem nos quarteirões") {
    const CityLayout city = generateCity(8, cityData().cidade);
    std::vector<const Placement*> predios;
    for (const Placement& p : city.instancias) {
        if (p.tipo == PlacementKind::Predio) predios.push_back(&p);
    }
    for (size_t i = 0; i < predios.size(); ++i) {
        const AABB& a = predios[i]->caixa;
        bool dentro = false;
        for (const Block& b : city.quarteiroes) {
            if (a.min.x >= b.interior.x0 - 0.01f && a.max.x <= b.interior.x1 + 0.01f &&
                a.min.z >= b.interior.z0 - 0.01f && a.max.z <= b.interior.z1 + 0.01f) {
                dentro = true;
            }
        }
        CHECK(dentro);
        for (size_t j = i + 1; j < predios.size(); ++j) {
            const AABB& b = predios[j]->caixa;
            const bool sobrepoe = a.min.x < b.max.x - 0.01f && a.max.x > b.min.x + 0.01f &&
                                  a.min.z < b.max.z - 0.01f && a.max.z > b.min.z + 0.01f;
            CHECK_FALSE(sobrepoe);
        }
    }
}

TEST_CASE("posicaoSegura mantém ponto válido e devolve o spawn para posição inválida") {
    const CityLayout city = generateCity(5, cityData().cidade);
    const Vec3 spawn = city.spawnPoint();
    const Vec3 ok = city.posicaoSegura(spawn);
    CHECK(ok.x == doctest::Approx(spawn.x));
    CHECK(ok.z == doctest::Approx(spawn.z));
    const Vec3 fora = city.posicaoSegura({1e5f, 0.0f, -1e5f});
    CHECK(fora.x == doctest::Approx(spawn.x));
    CHECK(fora.z == doctest::Approx(spawn.z));
    const Vec3 nan = city.posicaoSegura({std::nanf(""), 0.0f, 0.0f});
    CHECK(nan.x == doctest::Approx(spawn.x));
    // dentro de um prédio, no chão, também volta ao spawn; voando por cima, não
    for (const auto& inst : city.instancias) {
        if (!inst.colide) continue;
        const Vec3 c = inst.colisao.center();
        const Vec3 dentro = city.posicaoSegura({c.x, 0.0f, c.z});
        CHECK(dentro.x == doctest::Approx(spawn.x));
        const Vec3 voando = city.posicaoSegura({c.x, 20.0f, c.z});
        CHECK(voando.x == doctest::Approx(c.x));
        break;
    }
}
