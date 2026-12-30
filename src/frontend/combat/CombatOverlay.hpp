#pragma once

#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "raylib.h"

namespace warlock::fe {

// [#95] Uma linha do saque no aviso: a cor é a da raridade; `destaque` (raro ou melhor) ganha brilho e letra maior.
struct LinhaSaque {
    std::string texto;
    Color cor{150, 235, 255, 255};
    bool destaque = false;
};

// Feedback visual do combate (só 2D, por cima da cena): barra de vida de quem
// está brigando, números de dano subindo, marcador de acerto, tela vermelha
// quando o jogador apanha e o aviso de queda com a contagem para renascer.
class CombatOverlay {
public:
    void reset();
    void push(const CombatEvent& ev, const World& world);  // eventos do CombatSystem
    // [mobs] mob derrotado pelo jogador: "+XP" subindo do corpo e o saque no canto.
    void pushReward(const Vec3& pos, const std::string& nome, int xp, const std::vector<std::string>& itens);
    // [#95] Com a raridade de cada item: raro para cima aparece em destaque e dá a cor da borda.
    void pushReward(const Vec3& pos, const std::string& nome, int xp, const std::vector<LinhaSaque>& itens);
    // [chao] Aviso no mesmo painel, sem XP (ex.: item pego do chão).
    void pushNotice(const Vec3& pos, const std::string& titulo, const std::vector<std::string>& itens);
    // [chao] Itens pegos do chão, na cor de cada um.
    void pushPickup(const Vec3& pos, const std::string& titulo, const std::vector<LinhaSaque>& itens);
    void update(float dt);
    void draw(const Font& font, const Camera3D& cam, const World& world, const NpcSystem& npcs,
              const CombatRules& regras) const;

    float distanciaBarras = 32.0f;  // m: barras de vida além disso não aparecem
    float duracaoNumero = 1.1f;     // s que um número de dano fica na tela
    float duracaoRecompensa = 4.5f; // s que o aviso de XP e saque fica na tela
    float distanciaBarraMob = 14.0f; // m: mobs mais perto que isso sempre mostram a barra

private:
    void addReward(const Vec3& pos, const std::string& titulo, int xp, std::vector<LinhaSaque> itens);
    void drawBars(const Font& font, const Camera3D& cam, const World& world, const NpcSystem& npcs) const;
    void drawNumbers(const Font& font, const Camera3D& cam, const World& world) const;
    void drawRewards(const Font& font, const Camera3D& cam) const;
    void drawPlayerState(const Font& font, const World& world, const CombatRules& regras) const;

    struct Numero {
        EntityId alvo = kInvalidEntity;
        Vec3 pos;          // onde o alvo estava (se ele sumir)
        float valor = 0.0f;
        float t = 0.0f;
        float desvio = 0.0f;
        bool noJogador = false;
        std::string golpe;  // [golpes] nome do golpe especial (chute, voadora...)
    };
    std::vector<Numero> numeros_;
    struct Recompensa {
        Vec3 pos;
        std::string titulo;
        int xp = 0;
        std::vector<LinhaSaque> itens;
        float t = 0.0f;
    };
    std::vector<Recompensa> recompensas_;
    float dor_ = 0.0f;      // 1 = acabou de apanhar (borda vermelha)
    float acerto_ = 0.0f;   // 1 = acabou de acertar (marcador na mira)
    float tempo_ = 0.0f;
    std::string combo_;     // [golpes] último combo do jogador (faixa no centro)
    float comboT_ = 99.0f;  // s desde o último combo
    int sorteio_ = 0;
};

} // namespace warlock::fe
