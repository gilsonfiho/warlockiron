#pragma once

#include <string>

#include "ability/Ability.hpp"
#include "combat/CombatSystem.hpp"
#include "world/World.hpp"

namespace warlock {

// [habilidades] Resultado de um pedido de habilidade.
enum class AbilityResult { Ok, Inexistente, Passiva, Bloqueada, Recarga, SemEnergia, Morto };

// Lógica das habilidades de raça (issue #21). Não conhece raylib: gasta
// energia, controla recargas, aplica dano/atordoamento/marca nos alvos e
// mantém os bônus (passivas + ativos) nos campos de CombatState que o
// CombatSystem e o World usam. Só o jogador tem habilidades.
class AbilitySystem {
public:
    AbilityResult use(World& world, CombatSystem& combat, EntityId id, const std::string& habilidade,
                      const float* mira = nullptr);
    // Tecla 1..4 (slot 0..3) = n-ésima ativa da raça.
    AbilityResult useSlot(World& world, CombatSystem& combat, EntityId id, int slot, const float* mira = nullptr);

    // Recargas, duração dos bônus e marcas, regeneração das passivas.
    // Chamar no passo fixo, antes de CombatSystem::update.
    void update(World& world, float dt);

    // Soma das passivas e dos bônus ativos do personagem agora.
    static AbilityMods mods(const World& world, const Entity& e);
    static float cooldown(const Entity& e, const std::string& habilidade);
    static float buffLeft(const Entity& e, const std::string& habilidade);

private:
    static void refresh(const World& world, Entity& e);
};

} // namespace warlock
