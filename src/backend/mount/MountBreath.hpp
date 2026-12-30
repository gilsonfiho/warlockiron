#pragma once

#include "combat/CombatSystem.hpp"
#include "entity/Entity.hpp"
#include "mount/Mount.hpp"
#include "world/World.hpp"

namespace warlock {

// [sopro] Sopro de fogo da montaria (issue #178): bloco "sopro" de montarias.json. O dragão
// recua a cabeça (preparo), cospe o jato por alguns instantes e descansa (recarga). O jato é um
// cone em 3D que sai da boca, avança até o alcance, para em parede ou chão e ali se espalha.
enum class BreathResult { Ok, SemSopro, Bloqueado, Recarga, SemEnergia, Ocupado, Morto };

class MountBreath {
public:
    static const BreathDef* defFor(const World& world, const Entity& e);  // nullptr = a pé ou sem sopro
    static bool unlocked(const Entity& e, const BreathDef& b) { return e.progresso.nivel >= b.nivel; }

    // Boca da montaria no mundo (posição de referência; o frontend usa o osso da cabeça).
    static Vec3 mouth(const Entity& e, const BreathDef& b);
    // Direção do jato para a mira pedida: puxa para o inimigo mais perto dela e respeita o
    // quanto o pescoço vira.
    static Vec3 aim(const World& world, const CombatSystem& combat, const Entity& e, const BreathDef& b, const Vec3& mira);
    // O jato do instante (boca, direção e alcance em `e.montaria.sopro`) atinge `alvo`?
    static bool hits(const World& world, const Entity& e, const BreathDef& b, const Entity& alvo);

    static BreathResult start(World& world, const CombatSystem& combat, Entity& e, const Vec3& mira);
    // Passo fixo: preparo, jato, dano e recarga. `mira`: para onde o jogador `id` aponta agora.
    static void update(World& world, CombatSystem& combat, EntityId id, const Vec3& mira, float dt);
};

} // namespace warlock
