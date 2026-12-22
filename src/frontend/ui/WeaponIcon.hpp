#pragma once

#include <raylib.h>

#include "item/Item.hpp"

namespace warlock::fe::ui {

// [#94] Ícone vetorial de uma arma, desenhado pela categoria (espada, adaga, lança, pesada,
// pistola, fuzil, escopeta, arco, cajado, punho) na cor do item, com marcas da raridade:
// anel de brilho (incomum+), cantos (raro+) e coroa de faíscas (épico+, lendário pulsa).
// Devolve false se a categoria for desconhecida (o chamador desenha o ícone genérico).
bool drawWeaponIcon(const ItemDef& d, Rectangle r, float alpha, float tempo);

} // namespace warlock::fe::ui
