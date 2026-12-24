#include <doctest/doctest.h>

#include <cmath>

#include "city/CityGenerator.hpp"
#include "ride/Ride.hpp"
#include "traffic/Traffic.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dadosPilotar() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}
} // namespace

TEST_CASE("[pilotar] acelera, freia, dá ré e para sozinho") {
    World w;
    RideParams p;
    RideBody b;
    RideControl c;
    c.acelerar = 1.0f;
    for (int i = 0; i < 600; ++i) stepRide(b, p, c, 1.0f / 60.0f, w);
    CHECK(b.vel == doctest::Approx(p.velocidadeMax));
    CHECK(b.pos.z > 50.0f);  // yaw 0 anda para +Z
    c.acelerar = -1.0f;
    for (int i = 0; i < 120; ++i) stepRide(b, p, c, 1.0f / 60.0f, w);
    CHECK(b.vel <= 0.0f);  // freou (e começou a ré)
    for (int i = 0; i < 300; ++i) stepRide(b, p, c, 1.0f / 60.0f, w);
    CHECK(b.vel == doctest::Approx(-p.re));
    c = RideControl{};
    for (int i = 0; i < 600; ++i) stepRide(b, p, c, 1.0f / 60.0f, w);
    CHECK(b.vel == doctest::Approx(0.0f));
}

TEST_CASE("[pilotar] parado não gira; andando, D vira para a direita da tela") {
    World w;
    RideParams p;
    RideBody b;
    RideControl c;
    c.virar = 1.0f;
    stepRide(b, p, c, 0.5f, w);
    CHECK(b.yaw == doctest::Approx(0.0f));
    b.vel = 10.0f;
    c.acelerar = 1.0f;
    for (int i = 0; i < 30; ++i) stepRide(b, p, c, 1.0f / 60.0f, w);
    // Olhando para +Z, a direita da tela é -X.
    CHECK(b.pos.x < -0.1f);
}

TEST_CASE("[pilotar] prédio barra o veículo e a batida tira velocidade") {
    World w;
    w.addCollider(AABB{{-10.0f, 0.0f, 10.0f}, {10.0f, 20.0f, 20.0f}});
    RideParams p;
    RideBody b;
    b.vel = 15.0f;
    RideControl c;
    c.acelerar = 1.0f;
    float perda = 0.0f;
    for (int i = 0; i < 120; ++i) perda += stepRide(b, p, c, 1.0f / 60.0f, w);
    CHECK(b.pos.z + b.meioComprimento <= 10.05f);
    CHECK(perda > 5.0f);
    // Desce do lado livre, fora do prédio.
    const Vec3 s = rideExitPoint(b, 0.35f, w);
    CHECK(s.z < 10.0f);
}

TEST_CASE("[pilotar] conducao de veiculos.json e controle do jogador no tráfego") {
    const TrafficDefs& d = dadosPilotar().veiculos;
    const VehicleType* moto = d.find("moto_sintetica");
    const VehicleType* carga = d.find("cargueiro_industrial");
    REQUIRE(moto);
    REQUIRE(carga);
    CHECK(moto->conducao.velocidadeMax > carga->conducao.velocidadeMax);
    CHECK(carga->conducao.frenagem == doctest::Approx(16.0f));  // herdado do padrão
    CHECK(d.alcanceEntrar() > 0.5f);

    const CityLayout c = generateCity(dadosPilotar().cidade.mundo.seed, dadosPilotar().cidade);
    World w;
    c.applyTo(w);
    TrafficSystem t;
    t.build(c, dadosPilotar().cidade, d, 5);
    REQUIRE_FALSE(t.vehicles().empty());
    const uint32_t id = t.vehicles().front().id;
    const Vec3 lado = t.vehicles().front().pos + Vec3{0.0f, 0.0f, 0.0f};
    CHECK(t.nearest(lado, 1.0f) != nullptr);
    REQUIRE(t.takeControl(id));
    CHECK_FALSE(t.takeControl(id));
    // A IA não mexe no veículo do jogador.
    const Vec3 antes = t.find(id)->pos;
    for (int i = 0; i < 60; ++i) t.update(1.0f / 60.0f, &w);
    CHECK(lengthXZ(t.find(id)->pos - antes) < 1e-4f);
    // O jogador guia.
    RideControl rc;
    rc.acelerar = 1.0f;
    for (int i = 0; i < 60; ++i) t.drive(id, rc, 1.0f / 60.0f, w);
    CHECK(t.find(id)->vel > 1.0f);
    t.park(id);
    CHECK(t.find(id)->controle == VehicleControl::Estacionado);
    CHECK(t.find(id)->vel == doctest::Approx(0.0f));
}

TEST_CASE("[pilotar] carros estacionados da cidade viram veículos dirigíveis") {
    const TrafficDefs& d = dadosPilotar().veiculos;
    CityLayout c = generateCity(dadosPilotar().cidade.mundo.seed, dadosPilotar().cidade);
    size_t carros = 0;
    for (const Placement& p : c.instancias) carros += p.tipo == PlacementKind::Carro ? 1 : 0;
    REQUIRE(carros > 0);
    const std::vector<Placement> parados = TrafficSystem::takeParked(c, d);
    CHECK(parados.size() == carros);  // todo modelo de carro estacionado tem um tipo de veículo
    for (const Placement& p : c.instancias) CHECK(p.tipo != PlacementKind::Carro);
    World w;
    c.applyTo(w);
    TrafficSystem t;
    t.build(c, dadosPilotar().cidade, d, 5, parados);
    const Placement& p = parados.front();
    const Vehicle* v = t.nearest(p.pos, 0.5f);
    REQUIRE(v);
    CHECK(v->controle == VehicleControl::Estacionado);
    CHECK(d.tipos()[static_cast<size_t>(v->tipo)].modelo == p.modelo);
    // Fica parado sem jogador e anda quando ele assume.
    const uint32_t id = v->id;
    for (int i = 0; i < 60; ++i) t.update(1.0f / 60.0f, &w);
    CHECK(lengthXZ(t.find(id)->pos - p.pos) < 1e-4f);
    REQUIRE(t.takeControl(id));
    RideControl rc;
    rc.acelerar = 1.0f;
    for (int i = 0; i < 60; ++i) t.drive(id, rc, 1.0f / 60.0f, w);
    CHECK(t.find(id)->vel > 1.0f);
}

TEST_CASE("[pilotar] moto do tráfego anda com piloto à vista e fica vazia ao estacionar") {
    const GameData& d = dadosPilotar();
    const VehicleType* moto = d.veiculos.find("moto_sintetica");
    REQUIRE(moto != nullptr);
    REQUIRE(moto->piloto.visivel);
    const ModelDef* modelo = d.cidade.findModel(moto->modelo);
    REQUIRE(modelo != nullptr);
    // Banco, guidão e pedais ficam dentro da caixa do modelo.
    for (const Vec3& p : {moto->piloto.assento, moto->piloto.mao, moto->piloto.pe}) {
        CHECK(p.x <= modelo->max.x * modelo->escala);
        CHECK(p.y <= modelo->max.y * modelo->escala);
        CHECK(p.z >= modelo->min.z * modelo->escala);
        CHECK(p.z <= modelo->max.z * modelo->escala);
    }
    for (const std::string& r : moto->piloto.racas) CHECK(d.racas.find(r) != nullptr);

    const CityLayout cidade = generateCity(d.cidade.mundo.seed, d.cidade);
    TrafficSystem t;
    t.build(cidade, d.cidade, d.veiculos, 7);
    uint32_t id = 0;
    for (const Vehicle& v : t.vehicles()) {
        if (t.type(v).id != "moto_sintetica") {
            if (!t.type(v).piloto.visivel) CHECK(t.pilotRace(v).empty());
            continue;
        }
        id = v.id;
        CHECK_FALSE(t.pilotRace(v).empty());
    }
    REQUIRE(id != 0);
    REQUIRE(t.takeControl(id));
    CHECK(t.pilotRace(*t.find(id)).empty());  // agora é o jogador
    t.park(id);
    CHECK(t.pilotRace(*t.find(id)).empty());  // vazia no meio-fio
}

TEST_CASE("[motorista] todo veículo tem quem dirija, dentro da lataria") {
    const GameData& d = dadosPilotar();
    for (const VehicleType& t : d.veiculos.tipos()) {
        CAPTURE(t.id);
        REQUIRE(t.piloto.visivel);
        const ModelDef* modelo = d.cidade.findModel(t.modelo);
        REQUIRE(modelo != nullptr);
        CHECK(std::fabs(t.piloto.assento.x) <= modelo->max.x * modelo->escala);
        CHECK(t.piloto.teto <= modelo->max.y * modelo->escala);
        CHECK(t.piloto.assento.z >= modelo->min.z * modelo->escala);
        CHECK(t.piloto.assento.z <= modelo->max.z * modelo->escala);
        for (const std::string& r : t.piloto.racas) CHECK(d.racas.find(r) != nullptr);
    }
}

TEST_CASE("[motorista] carro só tem humanoide ao volante; a moto aceita qualquer raça com pernas") {
    const GameData& d = dadosPilotar();
    for (const VehicleType& t : d.veiculos.tipos()) {
        CAPTURE(t.id);
        CHECK(t.aceitaPiloto(false));
        CHECK(t.aceitaPiloto(true) == !t.carro());
        if (!t.carro()) continue;
        for (const std::string& id : t.piloto.racas) {
            const RaceDef* r = d.racas.find(id);
            REQUIRE(r != nullptr);
            CHECK_FALSE(r->sintetico);
        }
    }
    CHECK_FALSE(d.veiculos.find("moto_sintetica")->carro());
}
