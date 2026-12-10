#pragma once

#include "core/Math.hpp"

namespace warlock {

// Empurra um círculo (no plano XZ) para fora de uma caixa. Retorna true se
// houve colisão e, nesse caso, devolve a normal de saída em outNormal.
bool resolveCircleAABB(Vec3& center, float radius, const AABB& box, Vec3* outNormal = nullptr);

// Interseção de segmento com caixa (para câmera e linha de visão).
// Retorna a fração t em [0,1] do primeiro contato, ou um valor > 1 se não houver.
float segmentAABB(const Vec3& from, const Vec3& to, const AABB& box);

} // namespace warlock
