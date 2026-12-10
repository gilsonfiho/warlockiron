#pragma once

#include <vector>

#include "combat/CombatSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "raylib.h"

namespace warlock::fe {

// Feedback visual do combate (só 2D, por cima da cena): barra de vida de quem
// está brigando, números de dano subindo, marcador de acerto, tela vermelha
// quando o jogador apanha e o aviso de queda com a contagem para renascer.
class CombatOverlay {
public:
    void reset();
    void push(const CombatEvent& ev, const World& world);  // eventos do CombatSystem
    void update(float dt);
    void draw(const Font& font, const Camera3D& cam, const World& world, const NpcSystem& npcs,
              const CombatRules& regras) const;

    float distanciaBarras = 32.0f;  // m: barras de vida além disso não aparecem
    float duracaoNumero = 1.1f;     // s que um número de dano fica na tela

private:
    void drawBars(const Font& font, const Camera3D& cam, const World& world, const NpcSystem& npcs) const;
    void drawNumbers(const Font& font, const Camera3D& cam, const World& world) const;
    void drawPlayerState(const Font& font, const World& world, const CombatRules& regras) const;

    struct Numero {
        EntityId alvo = kInvalidEntity;
        Vec3 pos;          // onde o alvo estava (se ele sumir)
        float valor = 0.0f;
        float t = 0.0f;
        float desvio = 0.0f;
        bool noJogador = false;
    };
    std::vector<Numero> numeros_;
    float dor_ = 0.0f;      // 1 = acabou de apanhar (borda vermelha)
    float acerto_ = 0.0f;   // 1 = acabou de acertar (marcador na mira)
    float tempo_ = 0.0f;
    int sorteio_ = 0;
};

} // namespace warlock::fe
