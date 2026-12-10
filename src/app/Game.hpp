#pragma once

#include <set>
#include <string>

#include "raylib.h"

// [npcs]
#include "dialogue/Dialogue.hpp"
#include "npc/DialogueUI.hpp"
#include "npc/Interaction.hpp"
#include "npc/NpcOverlay.hpp"
#include "npc/NpcSystem.hpp"
#include "world/World.hpp"
// [npcs] fim

namespace warlock {

// Liga backend (simulação) e frontend (raylib). Cada frame:
// 1) lê input e converte em comandos para o backend,
// 2) avança a simulação com passo fixo,
// 3) desenha o estado atual.
class Game {
public:
    Game();
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    int run();

private:
    void update(float dt);
    void fixedUpdate(float dt);
    void draw();

    // [npcs]
    void initNpcs();
    void updateNpcs(float dt);
    void drawNpcScene() const;
    void drawNpcUi() const;
    void debugCapture();  // capturas automáticas (variáveis WARLOCK_SHOT*)
    // [npcs] fim

    std::string assetsDir_;
    Font uiFont_{};
    bool ownsFont_ = false;
    double accumulator_ = 0.0;
    float elapsed_ = 0.0f;
    bool quit_ = false;

    // [npcs]
    GameData data_;
    World world_{1337};
    NpcDatabase npcDb_;
    DialogueRegistry dialogos_;
    NpcSystem npcs_{1337};
    InteractionSystem interacao_;
    Conversation conversa_;
    std::set<std::string> flags_;  // flags definidas pelos diálogos (vão para o save)
    fe::DialogueUI dialogueUi_;
    fe::NpcOverlay npcOverlay_;
    EntityId alvoInteracao_ = kInvalidEntity;
    MoveInput inputJogador_;  // [npcs] TEMP: controle provisório do jogador
    Camera3D camera_{};       // [npcs] TEMP: câmera provisória
    // [npcs] fim
};

} // namespace warlock
