#pragma once

#include <cmath>

#include "core/Math.hpp"

namespace warlock {

// Converte os eixos de controle (frente/trás, direita/esquerda, -1..1) em uma
// direção no plano XZ do mundo, relativa ao yaw da câmera. O módulo fica
// limitado a 1 (diagonal não anda mais rápido). Puro, sem raylib.
inline Vec3 cameraRelativeMove(float cameraYaw, float eixoFrente, float eixoDireita) {
    const Vec3 frente = directionFromYaw(cameraYaw);
    // Olhando para +Z com Y para cima, a direita da tela é -X.
    const Vec3 direita{-frente.z, 0.0f, frente.x};
    Vec3 d = frente * eixoFrente + direita * eixoDireita;
    const float len = lengthXZ(d);
    if (len > 1.0f) d = d / len;
    return d;
}

// Fator de suavização exponencial independente do FPS:
// valor = lerp(valor, alvo, smoothFactor(taxa, dt)).
inline float smoothFactor(float taxa, float dt) { return 1.0f - std::exp(-taxa * dt); }

// Interpola ângulos pelo caminho mais curto.
inline float lerpAngle(float a, float b, float t) { return a + angleDelta(a, b) * t; }

} // namespace warlock
