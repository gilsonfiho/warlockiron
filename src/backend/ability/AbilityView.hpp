#pragma once

#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "combat/CombatDefs.hpp"

namespace warlock {

// Apresentação das habilidades sem janela (#148): o frontend só desenha o que sai daqui.

// Desenho que resume o que a habilidade faz. As passivas da árvore mostram o tipo do bônus.
enum class AbilityIcon { Passiva, Golpe, Tiro, Area, Avanco, Defesa, Bonus, Cura, Marca, Fogo };
AbilityIcon abilityIcon(const AbilityDef& a);

// Efeito em linhas curtas para o jogador ("Dano arcano: 18", "Alcance: 11 m"...). O dano já vem com a
// escala do nível e de `multHabilidade` (passivas da árvore), antes dos bônus e das defesas do alvo.
std::vector<std::string> abilityLines(const AbilityDef& a, const AbilityRules& regras, const CombatDefs& combate, int nivel,
                                      float multHabilidade = 1.0f);

} // namespace warlock
