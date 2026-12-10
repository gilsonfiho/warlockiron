#pragma once

#include <string>

#include "raylib.h"

// [cidade]
#include "city/CityLayout.hpp"
#include "city/CityRenderer.hpp"
#include "city/InspectCamera.hpp"
#include "render/Environment.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

namespace warlock {

// Liga backend (simulação) e frontend (raylib). Cada frame:
// 1) lê input e converte em comandos para o backend,
// 2) avança a simulação com passo fixo,
// 3) desenha o estado atual.
class Game {
public:
    Game();
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    int run();

private:
    void update(float dt);
    void fixedUpdate(float dt);
    void draw();

    // [cidade]
    void loadCity();
    void drawCityScene();
    void drawDistrictHud();
    void updateInspectCamera(float dt);  // temporária: remover com a câmera em 3ª pessoa
    void debugCapture();                 // WARLOCK_SHOT/WARLOCK_CAM: print automático

    std::string assetsDir_;
    Font uiFont_{};
    bool ownsFont_ = false;
    double accumulator_ = 0.0;
    float elapsed_ = 0.0f;
    bool quit_ = false;

    // [cidade]
    GameData data_;
    World world_;
    CityLayout city_;
    fe::Environment env_;
    fe::CityRenderer cityRenderer_;
    fe::InspectCamera inspectCam_;
    Camera3D camera_{};
    bool showColliders_ = false;
    int frame_ = 0;
};

} // namespace warlock
