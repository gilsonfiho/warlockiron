#pragma once

#include <array>
#include <cstdint>

#include "raylib.h"

namespace warlock::fe {

// [roupas] Refaz os materiais do modelo na cor da tinta, mantendo o relevo de luz e sombra da textura. Faixas
// neon (materiais com emissão) ficam como estão. É a mesma conta no corpo e na miniatura do inventário, para a
// peça ter a mesma cor nos dois. O modelo precisa ser só desta tinta (as texturas são trocadas).
void tintOutfit(Model& m, const std::array<uint8_t, 3>& tinta);

} // namespace warlock::fe
