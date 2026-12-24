#pragma once

#include <vector>

#include "ability/Ability.hpp"
#include "world/World.hpp"
#include "raylib.h"

namespace warlock::fe {

// [habilidades] Efeitos visuais simples das habilidades (dentro do BeginMode3D):
// anel que se expande no uso (área ou cone), raio de luz dos tiros, aura do bônus ativo, bolha da
// invulnerabilidade e losango vermelho sobre alvos marcados.
class AbilityFx {
public:
    void reset();
    void update(float dt, const World& world, const AbilityDatabase& db);
    void draw(const World& world, const AbilityDatabase& db, float tempo) const;

private:
    struct Pulso {
        Vector3 pos;
        float yaw = 0.0f;
        float alcance = 3.0f;
        float angulo = 360.0f;  // 360 = anel completo
        bool feixe = false;     // tiro estreito: raio de luz em vez do leque no chão
        Color cor;
        float t = 0.0f;
    };
    std::vector<Pulso> pulsos_;
    unsigned usosVistos_ = 0;
    bool primeiro_ = true;
};

} // namespace warlock::fe
