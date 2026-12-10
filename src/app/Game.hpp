#pragma once

#include <set>
#include <string>
#include <vector>

#include "raylib.h"

// [jogabilidade]
#include "camera/ThirdPersonCamera.hpp"
#include "character/CharacterRenderer.hpp"
#include "input/PlayerInput.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

// [cidade]
#include "city/CityLayout.hpp"
#include "city/CityRenderer.hpp"
#include "city/InspectCamera.hpp"
#include "render/Environment.hpp"
// [npcs]
#include "dialogue/Dialogue.hpp"
#include "npc/DialogueUI.hpp"
#include "npc/Interaction.hpp"
#include "npc/NpcOverlay.hpp"
#include "npc/NpcSystem.hpp"
// [npcs] fim
// [arcano]
#include "arcano/ArcanoDefs.hpp"
#include "arcano/ArcanoRenderer.hpp"
// [arcano] fim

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

    // [jogabilidade]
    void startGameplay();
    void cyclePlayerRace();  // TEMPORÁRIO: tecla F1
    void drawGameplayHud() const;

    // [cidade]
    void loadCity();
    void drawCityScene();
    void drawDistrictHud() const;
    const Camera3D& activeCamera() const;
    // [npcs]
    void initNpcs();
    void updateNpcs(float dt);
    bool dentroDoRaio(const Entity& e) const;  // culling por distância da câmera
    void drawNpcUi() const;
    void debugNpcs();  // WARLOCK_DEBUG_NPC / WARLOCK_DEBUG_DIALOGO (prints)
    // [npcs] fim
    // [arcano]
    void initArcano();
    void updateArcano(float dt);
    void writeBench() const;
    // [arcano] fim

    std::string assetsDir_;
    Font uiFont_{};
    bool ownsFont_ = false;
    double accumulator_ = 0.0;
    float elapsed_ = 0.0f;
    bool quit_ = false;

    // [jogabilidade]
    GameData data_;
    World world_;
    fe::CharacterRenderer characters_;
    fe::ThirdPersonCamera camera_;
    fe::PlayerInput playerInput_;
    std::string debugShot_;    // WARLOCK_DEBUG_SHOT: salva um print e fecha
    float debugShotTime_ = 4.0f;  // WARLOCK_DEBUG_SHOT_TIME (s)
    bool debugWalk_ = false;   // WARLOCK_DEBUG_WALK: anda sozinho (para prints)
    bool debugJump_ = false;

    // [cidade]
    CityLayout city_;
    fe::Environment env_;
    fe::CityRenderer cityRenderer_;
    fe::InspectCamera inspectCam_;  // depuração: F3 (voo livre) ou WARLOCK_CAM
    Camera3D inspectView_{};
    bool inspecting_ = false;
    bool showColliders_ = false;
    // [npcs]
    NpcDatabase npcDb_;
    DialogueRegistry dialogos_;
    NpcSystem npcs_{1337};
    InteractionSystem interacao_;
    Conversation conversa_;
    std::set<std::string> flags_;  // flags definidas pelos diálogos (vão para o save)
    fe::DialogueUI dialogueUi_;
    fe::NpcOverlay npcOverlay_;
    EntityId alvoInteracao_ = kInvalidEntity;
    float distanciaDesenho_ = 45.0f;  // m: personagens além disso não animam nem desenham
    // [npcs] fim
    // [arcano]
    ArcanoDefs arcanoDefs_;
    fe::ArcanoRenderer arcano_;
    std::vector<fe::ArcanoRenderer::AuraSource> auraBuf_;
    bool conversaArcana_ = false;   // houve círculo de runas para a conversa atual
    bool bench_ = false;            // WARLOCK_DEBUG_BENCH: sem vsync, mede o tempo de frame
    double benchSoma_ = 0.0;
    double benchMax_ = 0.0;
    int benchFrames_ = 0;
    // [arcano] fim
};

} // namespace warlock
