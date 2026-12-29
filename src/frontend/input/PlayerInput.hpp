#pragma once

#include "entity/Entity.hpp"
#include "raylib.h"

namespace warlock::fe {

// Mapeamento de teclas centralizado: mude aqui (ou em runtime) para remapear.
struct KeyBindings {
    int frente = KEY_W;
    int tras = KEY_S;
    int esquerda = KEY_A;
    int direita = KEY_D;
    int frenteAlt = KEY_UP;
    int trasAlt = KEY_DOWN;
    int esquerdaAlt = KEY_LEFT;
    int direitaAlt = KEY_RIGHT;
    int correr = KEY_LEFT_SHIFT;
    int correrAlt = KEY_RIGHT_SHIFT;
    int pular = KEY_SPACE;
    int descer = KEY_LEFT_CONTROL;       // agacha; [montarias] voadora desce
    int descerAlt = KEY_RIGHT_CONTROL;
    int montar = KEY_H;                  // [montarias] monta/desmonta
    int trocarMontaria = KEY_N;          // [montarias] próxima montaria liberada
    int atacar = MOUSE_BUTTON_LEFT;  // [combate] golpe corpo a corpo
    int golpeForte = MOUSE_BUTTON_RIGHT;  // [golpes] chute (no ar: voadora)

    // Gamepad (opcional)
    int gamepad = 0;
    float zonaMorta = 0.2f;
    int padPular = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;  // A / X
    int padCorrer = GAMEPAD_BUTTON_LEFT_THUMB;      // clicar o analógico esquerdo
    int padCorrerAlt = GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    int padAtacar = GAMEPAD_BUTTON_RIGHT_FACE_LEFT;  // X / quadrado
    int padGolpeForte = GAMEPAD_BUTTON_RIGHT_FACE_UP;  // [golpes] Y / triângulo
    int padDescer = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;   // [montarias] B / círculo
    int padMontar = GAMEPAD_BUTTON_LEFT_FACE_UP;       // [montarias] direcional para cima
};

// Converte teclado/gamepad em MoveInput (direção no mundo XZ relativa ao yaw
// da câmera). O Game manda o resultado para World::setInput.
class PlayerInput {
public:
    KeyBindings& bindings() { return keys_; }
    const KeyBindings& bindings() const { return keys_; }

    MoveInput poll(float cameraYaw) const;
    bool attackPressed() const;  // [combate] clique esquerdo ou botão do gamepad
    bool heavyPressed() const;   // [golpes] clique direito ou Y/triângulo
    bool mountPressed() const;      // [montarias] H
    bool nextMountPressed() const;  // [montarias] N

private:
    KeyBindings keys_;
};

} // namespace warlock::fe
