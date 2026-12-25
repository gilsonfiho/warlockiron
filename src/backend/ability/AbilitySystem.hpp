#pragma once

#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "combat/CombatSystem.hpp"
#include "world/World.hpp"

namespace warlock {

// [habilidades] Resultado de um pedido de habilidade.
enum class AbilityResult { Ok, Inexistente, Passiva, Bloqueada, Recarga, SemEnergia, Morto };

// Lógica das habilidades de raça (issue #21) e de classe (issue #148). Não conhece raylib: gasta
// energia, controla recargas, aplica dano/atordoamento/marca nos alvos e
// mantém os bônus (passivas + ativos) nos campos de CombatState que o
// CombatSystem e o World usam. Só o jogador tem habilidades.
class AbilitySystem {
public:
    AbilityResult use(World& world, CombatSystem& combat, EntityId id, const std::string& habilidade,
                      const float* mira = nullptr);
    // Tecla 1..4 (slot 0..3) = habilidade equipada nela (ver loadout).
    AbilityResult useSlot(World& world, CombatSystem& combat, EntityId id, int slot, const float* mira = nullptr);

    // Habilidade em cada tecla do personagem (nullptr = vazia).
    static std::vector<const AbilityDef*> loadout(const World& world, const Entity& e);
    // Põe a habilidade na tecla. Se ela já estava em outra, as duas trocam de lugar. false se for
    // passiva, de outra raça ou classe, ainda bloqueada pelo nível ou se a tecla não existir.
    static bool equip(const World& world, Entity& e, const std::string& habilidade, int slot);
    // Esvazia a tecla. false se já estava vazia ou não existe.
    static bool unequip(const World& world, Entity& e, int slot);

    // Recargas, duração dos bônus e marcas, regeneração das passivas.
    // Chamar no passo fixo, antes de CombatSystem::update.
    void update(World& world, float dt);

    // Custo e recarga para este personagem, com as passivas da árvore.
    static float cost(const World& world, const Entity& e, const AbilityDef& a);
    static float recharge(const World& world, const Entity& e, const AbilityDef& a);

    // Soma das passivas (raça e árvore) e dos bônus ativos do personagem agora.
    static AbilityMods mods(const World& world, const Entity& e);
    static float cooldown(const Entity& e, const std::string& habilidade);
    static float buffLeft(const Entity& e, const std::string& habilidade);

private:
    static void refresh(const World& world, Entity& e);
};

} // namespace warlock
