#pragma once

#include "campaign/Area.hpp"
#include "raylib.h"

namespace warlock::fe {

// [areas] Barreira de luz em volta de uma área restrita e o marco no centro. Fechada, é uma
// parede alta com linhas que sobem; aberta, só uma borda baixa. `esbarrao` (0..1) acende a
// parede quando o jogador bate nela.
void drawArea(const AreaSite& area, bool aberta, float esbarrao, float chao, float tempo);

} // namespace warlock::fe
