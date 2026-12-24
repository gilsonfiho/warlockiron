#pragma once

#include <unordered_map>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "raylib.h"

namespace warlock::fe {

// [#124] Flecha de luz: haste clara, ponta e penas na cor da arma, com halo. `brilho` 0..1.
void drawArrow(Vector3 cauda, Vector3 direcao, float comprimento, Color cor, float brilho);

// [#124] Flechas e virotes disparados (dentro do BeginMode3D): o projétil com um rastro de luz
// até onde ele já passou, o clarão do impacto e a flecha cravada por um instante.
class ProjectileFx {
public:
    void reset() { vistos_.clear(); }
    void update(float dt, const std::vector<Projectile>& projeteis, const World& world);
    void draw(const Camera3D& cam, const std::vector<Projectile>& projeteis) const;

private:
    struct Visual {
        Color cor = WHITE;
        bool forte = false;
        bool noAlvo = false;    // cravou em alguém: acompanha o corpo
        bool cravou = false;
        Vector3 desvio{0, 0, 0};  // do pé do alvo até a flecha
        Vector3 pos{0, 0, 0};
        Vector3 direcao{0, 0, 1};
        bool some = false;      // o alvo caiu ou saiu do mundo
        bool vivo = true;
    };
    std::unordered_map<uint32_t, Visual> vistos_;  // por Projectile::id
};

} // namespace warlock::fe
