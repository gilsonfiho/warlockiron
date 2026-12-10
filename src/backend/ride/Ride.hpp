#pragma once

#include <cstdint>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

class World;

// [pilotar] Mecânica genérica de pilotar algo: veículos do tráfego hoje,
// montarias (cavalos, grifos, dragões) depois. Sem raylib.

// Como o pilotável responde (assets/data: "conducao" em veiculos.json).
struct RideParams {
    float velocidadeMax = 18.0f;  // m/s para frente
    float re = 5.0f;              // m/s de ré
    float aceleracao = 7.0f;      // m/s²
    float frenagem = 16.0f;       // m/s² ao frear (tecla contrária ao movimento)
    float atrito = 2.5f;          // m/s² soltando o acelerador
    float freioMao = 22.0f;       // m/s²
    float giro = 1.9f;            // rad/s com o volante todo virado
    float velocidadeGiroPleno = 5.0f;  // abaixo disso o giro é proporcional (parado não gira)
    float perdaBatida = 0.35f;    // fração da velocidade que sobra numa batida de frente
};

// Lê os campos presentes em j por cima de base (campos ausentes ficam como estão).
RideParams parseRideParams(const Json& j, const RideParams& base = {});

// Comando do frame: acelerar -1..1 (negativo freia/dá ré), virar -1..1 (+ = direita).
struct RideControl {
    float acelerar = 0.0f;
    float virar = 0.0f;
    bool freioMao = false;
};

// Corpo pilotado: caixa orientada no plano XZ.
struct RideBody {
    Vec3 pos;
    float yaw = 0.0f;
    float vel = 0.0f;  // m/s ao longo da frente (negativo = ré)
    float meiaLargura = 1.0f;
    float meioComprimento = 2.2f;
};

// Avança um passo fixo: acelera, vira e colide com os prédios e os limites do
// mundo. Devolve a velocidade perdida em batidas (m/s), para som e tremor.
float stepRide(RideBody& b, const RideParams& p, const RideControl& c, float dt, const World& world);

// Empurra o círculo (p, raio) para fora da caixa orientada (centro, yaw,
// meias medidas). Devolve true e a normal (no plano XZ) se havia contato.
bool pushOutOfBox(Vec3& p, float raio, const Vec3& centro, float yaw, float meiaLargura, float meioComprimento,
                  Vec3* normal = nullptr);

// Onde o piloto desce: lado esquerdo, senão direito, senão atrás, senão frente
// (o primeiro lugar livre de prédios).
Vec3 rideExitPoint(const RideBody& b, float raio, const World& world);

// Quem está pilotando o quê.
enum class RideKind : uint8_t { Nenhum, Veiculo, Montaria };
struct RideSeat {
    RideKind tipo = RideKind::Nenhum;
    uint32_t id = 0;
    bool active() const { return tipo != RideKind::Nenhum; }
    void clear() { *this = RideSeat{}; }
};

} // namespace warlock
