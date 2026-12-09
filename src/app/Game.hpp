#pragma once

#include <string>

#include "raylib.h"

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

    std::string assetsDir_;
    Font uiFont_{};
    bool ownsFont_ = false;
    double accumulator_ = 0.0;
    float elapsed_ = 0.0f;
    bool quit_ = false;
};

} // namespace warlock
