#include "input/PlayerInput.hpp"

#include <cmath>

#include "core/Controls.hpp"

namespace warlock::fe {

MoveInput PlayerInput::poll(float cameraYaw) const {
    const KeyBindings& k = keys_;
    auto down = [](int a, int b) { return IsKeyDown(a) || IsKeyDown(b); };

    float frente = 0.0f;
    float direita = 0.0f;
    if (down(k.frente, k.frenteAlt)) frente += 1.0f;
    if (down(k.tras, k.trasAlt)) frente -= 1.0f;
    if (down(k.direita, k.direitaAlt)) direita += 1.0f;
    if (down(k.esquerda, k.esquerdaAlt)) direita -= 1.0f;
    bool correr = down(k.correr, k.correrAlt);
    bool pular = IsKeyPressed(k.pular);
    bool subir = IsKeyDown(k.pular);                          // [montarias]
    bool descer = down(k.descer, k.descerAlt);                // [montarias]

    if (IsGamepadAvailable(k.gamepad)) {
        const float gx = GetGamepadAxisMovement(k.gamepad, GAMEPAD_AXIS_LEFT_X);
        const float gy = GetGamepadAxisMovement(k.gamepad, GAMEPAD_AXIS_LEFT_Y);
        if (std::sqrt(gx * gx + gy * gy) > k.zonaMorta) {
            direita += gx;
            frente -= gy;  // analógico para cima é negativo
        }
        correr = correr || IsGamepadButtonDown(k.gamepad, k.padCorrer) ||
                 IsGamepadButtonDown(k.gamepad, k.padCorrerAlt);
        pular = pular || IsGamepadButtonPressed(k.gamepad, k.padPular);
        subir = subir || IsGamepadButtonDown(k.gamepad, k.padPular);
        descer = descer || IsGamepadButtonDown(k.gamepad, k.padDescer);
    }

    MoveInput in;
    in.direcao = cameraRelativeMove(cameraYaw, frente, direita);
    in.correr = correr;
    in.pular = pular;
    in.subir = subir;
    in.descer = descer;
    return in;
}

// [montarias] H monta/desmonta; N troca a montaria escolhida.
bool PlayerInput::mountPressed() const {
    return IsKeyPressed(keys_.montar) ||
           (IsGamepadAvailable(keys_.gamepad) && IsGamepadButtonPressed(keys_.gamepad, keys_.padMontar));
}
bool PlayerInput::nextMountPressed() const { return IsKeyPressed(keys_.trocarMontaria); }

bool PlayerInput::attackPressed() const {
    if (IsMouseButtonPressed(keys_.atacar)) return true;
    return IsGamepadAvailable(keys_.gamepad) && IsGamepadButtonPressed(keys_.gamepad, keys_.padAtacar);
}

bool PlayerInput::heavyPressed() const {
    if (IsMouseButtonPressed(keys_.golpeForte)) return true;
    return IsGamepadAvailable(keys_.gamepad) && IsGamepadButtonPressed(keys_.gamepad, keys_.padGolpeForte);
}

} // namespace warlock::fe
