#pragma once

#include <map>
#include <vector>

#include "city/CityRenderer.hpp"
#include "raylib.h"
#include "render/Environment.hpp"
#include "traffic/Traffic.hpp"

namespace warlock::fe {

// [veiculos] Desenha o tráfego: modelo do veículo (flutuando, se levita),
// neon sob o chassi, faróis e lanternas (freio mais forte), anel de runas do
// núcleo rúnico e rastro de luz. Só perto da câmera.
class TrafficRenderer {
public:
    void reset() { rastros_.clear(); }
    void update(float dt, const TrafficSystem& traffic);
    // [farol] Luz de verdade à frente do veículo do jogador e dos mais próximos
    // (ilumina chão, paredes e gente). Chamar antes de env.beginFrame.
    void pushLights(Environment& env, const Camera3D& cam, const TrafficSystem& traffic) const;
    // [motorista] Volante à frente do motorista, centrado entre as duas mãos.
    static void drawWheel(Vector3 pos, float yaw, const VehicleSeat& lugar);
    // [motorista] Vidros dos veículos com alguém dentro; chamar depois de desenhar os motoristas.
    void drawGlass(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city, Environment& env,
                   float tempo) const;
    void draw(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city, Environment& env, float tempo) const;

    // m acima do asfalto em que o veículo é desenhado (0 = rodas no chão).
    static float flutua(const Vehicle& v, const VehicleType& t, float tempo);

private:
    struct Rastro {
        std::vector<Vector3> pontos;  // mais novo no fim
        float acumulado = 0.0f;
    };
    std::map<uint32_t, Rastro> rastros_;
};

} // namespace warlock::fe
