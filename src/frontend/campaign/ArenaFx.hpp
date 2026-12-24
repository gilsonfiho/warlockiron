#pragma once

#include "boss/Boss.hpp"

namespace warlock::fe {

// [chefe] Câmara fechada sob o Centro Neon: chão, paredes e teto escondem a cidade.
void drawArenaRoom(const BossDef& def, float tempo);
// Aviso no chão: a área enche conforme o golpe se aproxima (progresso 0..1).
void drawBossTelegraph(const BossStrike& golpe, float progresso);
// Clarão de um golpe que acabou de cair (forca 1..0).
void drawBossImpact(const BossStrike& golpe, float forca);

} // namespace warlock::fe
