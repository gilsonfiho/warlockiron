#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "core/Math.hpp"
#include "core/Random.hpp"
#include "data/Json.hpp"
#include "ride/Ride.hpp"

namespace warlock {

class CityLayout;
class World;

// [pilotar] Lugar do piloto num veículo em que ele fica à vista ("piloto" em
// veiculos.json). Pontos em metros a partir do centro do veículo no chão:
// x para o lado (positivo = esquerda; mãos e pés abrem a partir do x do assento,
// espelhados), y para cima, z para a frente.
struct VehicleSeat {
    bool visivel = false;    // false = ninguém é desenhado (veículo fechado)
    Vec3 assento;            // superfície do banco
    Vec3 mao;                // manopla do guidão ou mão no volante
    Vec3 pe;                 // pedaleira
    float tronco = 0.0f;     // rad que o tronco inclina para a frente
    float teto = 0.0f;       // [motorista] altura do topo da cabeça num carro fechado (0 = usa assento.y)
    float volante = 0.0f;    // [motorista] raio do volante (0 = guidão de moto); mao.x/y/z dá o centro e as mãos
    bool aroNoModelo = false; // o .glb já traz o volante (van), não desenhar outro
    std::vector<std::string> racas;  // raças sorteadas para os pilotos do tráfego
};

// [veiculos] Tipos de veículo do tráfego ambiente (assets/data/veiculos.json, issue #16).
struct VehicleType {
    std::string id;
    std::string nome;
    std::string lore;
    std::string modelo;      // id em modelos_cidade.json
    float velocidade = 9.0f; // m/s
    float levitacao = 0.0f;  // m acima do asfalto (0 = rodas)
    Rgb neon{80, 200, 255};
    bool runico = false;     // anel de runas sob o veículo
    bool rastro = false;     // faixa de luz atrás
    std::string som;
    RideParams conducao;     // [pilotar] como responde quando o jogador dirige
    VehicleSeat piloto;      // [pilotar] onde o piloto aparece sentado

    bool carro() const { return piloto.volante > 0.0f; }
    // [motorista] Carro (tem volante) só é dirigido por humanoide; raça sintética só leva o resto.
    bool aceitaPiloto(bool sintetico) const { return !sintetico || !carro(); }
};

struct TrafficDistrict {
    std::string distrito;
    int quantidade = 0;
    std::vector<WeightedId> tipos;  // id = tipo de veículo
};

struct TrafficRules {
    float faixa = 1.75f;
    float verde = 9.0f;
    float amarelo = 2.0f;
    float todosVermelhos = 2.0f;
    float distanciaSeguranca = 2.5f;
    float aceleracao = 4.0f;
    float frenagem = 10.0f;
    float chanceReto = 0.6f;
    float ciclo() const { return 2.0f * (verde + amarelo + todosVermelhos); }
};

class TrafficDefs {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const TrafficRules& regras() const { return regras_; }
    const std::vector<VehicleType>& tipos() const { return tipos_; }
    const std::vector<TrafficDistrict>& distritos() const { return distritos_; }
    const VehicleType* find(const std::string& id) const;
    float alcanceEntrar() const { return alcanceEntrar_; }  // [pilotar] m até a lataria

private:
    TrafficRules regras_;
    float alcanceEntrar_ = 1.6f;
    std::vector<VehicleType> tipos_;
    std::vector<TrafficDistrict> distritos_;
};

enum class TrafficLight : uint8_t { Verde, Amarelo, Vermelho };

// [pilotar] Quem guia o veículo: a IA do tráfego, o jogador ou ninguém (estacionado).
enum class VehicleControl : uint8_t { Ia, Jogador, Estacionado };

// Um veículo em movimento. Anda pela grade de ruas: reta até o próximo
// cruzamento, curva (Bézier) dentro do cruzamento e assim por diante.
struct Vehicle {
    uint32_t id = 0;
    int tipo = 0;          // índice em TrafficDefs::tipos()
    int distrito = 0;      // índice em CityLayout::distritos (não sai dele)
    Vec3 pos;
    float yaw = 0.0f;
    float vel = 0.0f;
    float meiaLargura = 1.0f;
    float meioComprimento = 2.3f;
    float altura = 1.4f;   // [#128] topo da lataria, onde se sobe
    bool freando = false;  // luz de freio
    float giroRodas = 0.0f;  // [#167] rad em volta do eixo (cresce andando para a frente)
    float esterco = 0.0f;    // [#167] rad das rodas da frente (mesmo sinal do yaw)
    VehicleControl controle = VehicleControl::Ia;  // [pilotar]
    // Trajeto: nó de destino (i, j), direção (0 +X, 1 +Z, 2 -X, 3 -Z)
    int ni = 0, nj = 0, dir = 0;
    bool naCurva = false;
    Vec3 p0, p1, p2;       // reta: p0 -> p2; curva: Bézier quadrática
    float s = 0.0f;        // m percorridos no trecho
    float comprimento = 1.0f;
};

// Tráfego ambiente: veículos nas faixas, parando em semáforos, atrás de
// outros veículos e diante de pedestres; empurra quem encostar neles. Sem raylib.
class TrafficSystem {
public:
    // [pilotar] estacionados: carros da cidade que viram veículos parados (dirigíveis com F).
    void build(const CityLayout& city, const CityDefs& cidade, const TrafficDefs& defs, uint64_t seed,
               const std::vector<Placement>& estacionados = {});
    // [pilotar] Tira da cidade os carros estacionados (PlacementKind::Carro) cujo
    // modelo é de algum tipo de veículo e os devolve, para build() os pôr na rua.
    static std::vector<Placement> takeParked(CityLayout& city, const TrafficDefs& defs);
    void clear() { veiculos_.clear(); }
    void update(float dt, World* world = nullptr);

    const std::vector<Vehicle>& vehicles() const { return veiculos_; }
    std::vector<Vehicle>& vehicles() { return veiculos_; }
    const TrafficDefs* defs() const { return defs_; }
    const VehicleType& type(const Vehicle& v) const { return defs_->tipos()[static_cast<size_t>(v.tipo)]; }

    // [pilotar] Raça do piloto que guia o veículo pela IA (sempre a mesma para o
    // mesmo veículo). Vazio: estacionado, com o jogador ou de tipo sem piloto à vista.
    const std::string& pilotRace(const Vehicle& v) const;

    // [pilotar] Veículo pelo id, o mais perto de p (até alcance da lataria) e o
    // controle do jogador: assumir, guiar um passo e largar (fica estacionado).
    Vehicle* find(uint32_t id);
    const Vehicle* find(uint32_t id) const;
    const Vehicle* nearest(const Vec3& p, float alcance) const;
    bool takeControl(uint32_t id);
    void park(uint32_t id);
    // Guia o veículo do jogador; devolve a velocidade perdida em batidas.
    float drive(uint32_t id, const RideControl& c, float dt, const World& world);
    RideBody body(const Vehicle& v) const;

    // Sinal do cruzamento (i, j) para quem anda no eixo X (ou Z).
    TrafficLight light(int i, int j, bool eixoX) const;
    float time() const { return tempo_; }
    Vec3 nodePos(int i, int j) const;

private:
    Vec3 forward(int dir) const;
    bool inGrid(int i, int j) const { return i >= 0 && j >= 0 && i <= nx_ && j <= nz_; }
    int segmentDistrict(int i, int j, int dir) const;  // trecho que sai de (i, j) na direção dir
    void startStraight(Vehicle& v, int i, int j, int dir);  // reta de (i, j) até o próximo nó
    void startTurn(Vehicle& v);                              // escolhe a saída no nó (ni, nj)
    void place(Vehicle& v) const;
    // [#167] Gira as rodas pelo que andou e esterça pela curva que fez desde yawAntes;
    // parado, segue o volante (virar -1..1, + = direita).
    static void rolarRodas(Vehicle& v, float yawAntes, float virar, float dt);
    float desiredSpeed(const Vehicle& v, const World* world) const;

    const CityLayout* city_ = nullptr;
    const TrafficDefs* defs_ = nullptr;
    std::vector<Vehicle> veiculos_;
    Random rng_;
    float tempo_ = 0.0f;
    int nx_ = 0, nz_ = 0;
    float cell_ = 48.0f;
    float meiaRua_ = 6.0f;
    Vec3 origem_;
    std::vector<float> fase_;  // atraso do semáforo por nó
};

} // namespace warlock
