#include <doctest/doctest.h>

#include <cmath>
#include <set>

#include "city/CityGenerator.hpp"
#include "traffic/Traffic.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}
const CityLayout& cidade() {
    static CityLayout c = generateCity(dados().cidade.mundo.seed, dados().cidade);
    return c;
}
bool noAsfalto(const CityLayout& c, const Vec3& p) {
    for (const Street& s : c.ruas) {
        if (s.area.contains(p)) return true;
    }
    for (const RectXZ& x : c.cruzamentos) {
        if (x.contains(p)) return true;
    }
    return false;
}
} // namespace

TEST_CASE("veiculos.json: tipos com lore e tráfego próprio por distrito") {
    const TrafficDefs& d = dados().veiculos;
    REQUIRE(d.tipos().size() >= 5);
    for (const VehicleType& t : d.tipos()) {
        INFO("tipo " << t.id);
        CHECK_FALSE(t.lore.empty());
        CHECK(dados().cidade.findModel(t.modelo) != nullptr);
    }
    std::set<std::string> distritos;
    for (const TrafficDistrict& td : d.distritos()) {
        CHECK(td.quantidade > 0);
        CHECK_FALSE(td.tipos.empty());
        distritos.insert(td.distrito);
    }
    for (const District& di : dados().cidade.distritos) CHECK(distritos.count(di.id) == 1);
    std::string err;
    TrafficDefs ruim;
    CHECK_FALSE(ruim.loadFromJson(Json::parse(R"({"tipos":[{"id":"a","modelo":"x"}],"distritos":[{"distrito":"d","tipos":[{"tipo":"b"}]}]})"), &err));
}

TEST_CASE("Semáforo nunca abre os dois eixos ao mesmo tempo") {
    TrafficSystem t;
    t.build(cidade(), dados().cidade, dados().veiculos, 7);
    for (int k = 0; k < 600; ++k) {
        t.update(0.1f);
        for (int i = 0; i < 3; ++i) {
            const bool x = t.light(i, 2, true) != TrafficLight::Vermelho;
            const bool z = t.light(i, 2, false) != TrafficLight::Vermelho;
            CHECK_FALSE((x && z));
        }
    }
}

TEST_CASE("Tráfego anda nas ruas, fica no distrito e não bate") {
    const CityLayout& c = cidade();
    TrafficSystem t;
    t.build(c, dados().cidade, dados().veiculos, 42);
    REQUIRE(t.vehicles().size() >= 30);
    std::set<int> distritos;
    std::vector<Vec3> inicio;
    for (const Vehicle& v : t.vehicles()) {
        distritos.insert(v.distrito);
        inicio.push_back(v.pos);
    }
    CHECK(distritos.size() == c.distritos.size());
    int colisoes = 0;
    for (int k = 0; k < 90 * 30; ++k) {  // 90 s
        t.update(1.0f / 30.0f);
        if (k % 15) continue;
        const auto& vs = t.vehicles();
        for (size_t a = 0; a < vs.size(); ++a) {
            CHECK(noAsfalto(c, vs[a].pos));
            for (size_t b = a + 1; b < vs.size(); ++b) {
                if (lengthXZ(vs[a].pos - vs[b].pos) < 1.2f) ++colisoes;
            }
        }
    }
    CHECK(colisoes == 0);
    int andaram = 0;
    for (size_t i = 0; i < t.vehicles().size(); ++i) {
        if (lengthXZ(t.vehicles()[i].pos - inicio[i]) > 20.0f) ++andaram;
    }
    CHECK(andaram > static_cast<int>(t.vehicles().size()) / 2);
}

TEST_CASE("Veículo para diante do jogador e empurra quem encosta") {
    const CityLayout& c = cidade();
    World w(1);
    w.setData(&dados());
    TrafficSystem t;
    t.build(c, dados().cidade, dados().veiculos, 3);
    REQUIRE_FALSE(t.vehicles().empty());
    Vehicle& v = t.vehicles().front();
    // Jogador na faixa, 10 m à frente.
    const Vec3 f = directionFromYaw(v.yaw);
    const EntityId p = w.spawnCharacter("J", "humano", EntityKind::Player, v.pos + f * 10.0f, 0.0f);
    for (int k = 0; k < 8 * 30; ++k) t.update(1.0f / 30.0f, &w);
    const Entity& e = *w.get(p);
    const Vehicle& depois = t.vehicles().front();
    CHECK(lengthXZ(depois.pos - e.pos) > depois.meioComprimento + e.raio);
    CHECK(depois.vel < 0.5f);
    // Encostado no capô: é empurrado para fora.
    w.get(p)->pos = depois.pos + directionFromYaw(depois.yaw) * (depois.meioComprimento * 0.5f);
    t.update(1.0f / 30.0f, &w);
    const Vec3 d = w.get(p)->pos - t.vehicles().front().pos;
    const Vehicle& vv = t.vehicles().front();
    const Vec3 fv = directionFromYaw(vv.yaw);
    const Vec3 rv{-fv.z, 0.0f, fv.x};
    const bool fora = std::fabs(dot(d, fv)) >= vv.meioComprimento + e.raio - 0.05f ||
                      std::fabs(dot(d, rv)) >= vv.meiaLargura + e.raio - 0.05f;
    CHECK(fora);
}
