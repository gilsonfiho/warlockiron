#pragma once

#include <string>

#include "npc/NpcSystem.hpp"
#include "race/Race.hpp"
#include "raylib.h"

namespace warlock::fe {

// Elementos 2D desenhados por cima da cena 3D (chamar fora do BeginMode3D):
// nome flutuante sobre a cabeça, balão de fala e o prompt de interação.
struct NpcOverlay {
    float distanciaNomes = 30.0f;  // m: além disso o nome some

    void drawNames(const Font& font, const Camera3D& cam, const World& world,
                   const NpcSystem& npcs, EntityId emFoco) const;
    // "[E] Falar com <nome>" flutuando acima do NPC alvo.
    void drawPrompt(const Font& font, const Camera3D& cam, const World& world, EntityId alvo) const;
};

// [npcs] TEMP: marcador simples (cápsula com a cor e a altura da raça) até o
// merge com CharacterRenderer::draw da feature de jogabilidade.
void drawCharacterPlaceholder(const Entity& e, const RaceRegistry& racas, float tempo);

} // namespace warlock::fe
