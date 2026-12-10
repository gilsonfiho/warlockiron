#include "Game.hpp"

#include <cmath>
#include <cstdlib>
#include <string>

#include "Assets.hpp"
#include "rlgl.h"
#include "core/Version.hpp"

#ifndef WARLOCK_SOURCE_ASSETS
#define WARLOCK_SOURCE_ASSETS ""
#endif

namespace warlock {
namespace {
constexpr int kWindowWidth = 1600;
constexpr int kWindowHeight = 900;
constexpr double kFixedStep = 1.0 / 60.0;
} // namespace

Game::Game() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    const std::string title = std::string(kGameName) + " " + kVersion;
    InitWindow(kWindowWidth, kWindowHeight, title.c_str());
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    assetsDir_ = fe::findAssetsDir(WARLOCK_SOURCE_ASSETS);
    uiFont_ = fe::loadUiFont(assetsDir_ + "/fonts/ui.ttf", 64);
    ownsFont_ = uiFont_.texture.id != GetFontDefault().texture.id;

    startGameplay();  // [jogabilidade]
}

Game::~Game() {
    // [jogabilidade] recursos de GPU antes de fechar a janela
    characters_.unload();
    testScene_.unload();
    if (ownsFont_) UnloadFont(uiFont_);
    CloseWindow();
}

int Game::run() {
    while (!WindowShouldClose() && !quit_) {
        const float dt = GetFrameTime();
        update(dt);

        accumulator_ += dt;
        if (accumulator_ > 0.25) accumulator_ = 0.25; // evita espiral após travadas
        while (accumulator_ >= kFixedStep) {
            fixedUpdate(static_cast<float>(kFixedStep));
            accumulator_ -= kFixedStep;
        }

        draw();
    }
    return 0;
}

void Game::update(float dt) {
    elapsed_ += dt;
    if (IsKeyPressed(KEY_ESCAPE)) quit_ = true;

    // [jogabilidade] input -> MoveInput (antes do passo fixo), câmera e animação
    if (IsKeyPressed(KEY_F1)) cyclePlayerRace();
    if (Entity* p = world_.player()) {
        MoveInput in = playerInput_.poll(camera_.yaw());
        if (debugWalk_) {
            in.direcao = directionFromYaw(camera_.yaw());
            in.correr = std::fmod(elapsed_, 4.0f) > 1.5f;
            if (debugJump_) in.pular = in.pular || std::fmod(elapsed_, 1.9f) < dt;
            camera_.setYawPitch(camera_.yaw() + dt * 0.25f, camera_.pitch());
        }
        world_.setInput(p->id, in);
        camera_.update(dt, *p, world_);
    }
    for (const Entity& e : world_.entities()) characters_.update(e, dt);

    if (!debugShot_.empty() && elapsed_ > debugShotTime_) {
        // TakeScreenshot da raylib 5.5 erra o tamanho com escala de DPI no Windows.
        const int w = GetRenderWidth();
        const int h = GetRenderHeight();
        unsigned char* px = rlReadScreenPixels(w, h);
        Image img{px, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        ExportImage(img, debugShot_.c_str());
        UnloadImage(img);
        quit_ = true;
    }
}

void Game::fixedUpdate(float dt) {
    world_.update(dt);  // [jogabilidade]
}

// [jogabilidade] ------------------------------------------------------------
void Game::startGameplay() {
    std::vector<std::string> erros;
    data_.loadAll(assetsDir_, &erros);
    for (const auto& e : erros) TraceLog(LOG_WARNING, "%s", e.c_str());
    world_.reset(1337);
    world_.setData(&data_);
    characters_.load(assetsDir_, data_.racas);

    const char* raca = std::getenv("WARLOCK_DEBUG_RACE");
    world_.spawnCharacter("Viajante", raca ? raca : "humano", EntityKind::Player, Vec3{0, 0, 0});
    buildTestScene();

    if (const char* shot = std::getenv("WARLOCK_DEBUG_SHOT")) debugShot_ = shot;
    if (const char* t = std::getenv("WARLOCK_DEBUG_SHOT_TIME")) debugShotTime_ = static_cast<float>(std::atof(t));
    if (const char* walk = std::getenv("WARLOCK_DEBUG_WALK")) {
        debugWalk_ = true;
        debugJump_ = std::string(walk) == "2";  // 2 = anda e pula
    }
    camera_.reset(*world_.player());
    if (const char* yaw = std::getenv("WARLOCK_DEBUG_YAW")) {
        camera_.setYawPitch(static_cast<float>(std::atof(yaw)), 0.25f);
    }
    if (const char* dist = std::getenv("WARLOCK_DEBUG_DIST")) {
        camera_.settings().distanciaInicial = static_cast<float>(std::atof(dist));
        camera_.resetZoom();
    }
}

// TEMPORÁRIO: cena de teste isolada até a cidade (feature/ambiente-cidade) chegar.
void Game::buildTestScene() {
    testScene_.build(assetsDir_, world_);
    characters_.setShader(testScene_.shader());
    // Fila com todas as raças, de frente para o jogador, para comparar modelos.
    const auto& racas = data_.racas.all();
    const float passo = 2.4f;
    const float x0 = -passo * static_cast<float>(racas.size() - 1) * 0.5f;
    for (size_t i = 0; i < racas.size(); ++i) {
        world_.spawnCharacter(racas[i].nome, racas[i].id, EntityKind::Npc,
                              Vec3{x0 + passo * static_cast<float>(i), 0.0f, 6.0f}, kPi);
    }
}

// TEMPORÁRIO: F1 troca a raça do jogador entre as 7 para testar os modelos.
void Game::cyclePlayerRace() {
    Entity* p = world_.player();
    const auto& racas = data_.racas.all();
    if (!p || racas.empty()) return;
    size_t i = 0;
    while (i < racas.size() && racas[i].id != p->racaId) ++i;
    const RaceDef& r = racas[(i + 1) % racas.size()];
    const Vec3 pos = p->pos;
    const float yaw = p->yaw;
    world_.remove(p->id);
    characters_.forget(p->id);
    world_.spawnCharacter("Viajante", r.id, EntityKind::Player, pos, yaw);
}

void Game::drawGameplayHud() const {
    const Entity* p = world_.player();
    if (!p) return;
    const RaceDef* r = data_.racas.find(p->racaId);
    const std::string linha = std::string(p->nome) + " | " + (r ? r->nome : p->racaId);
    fe::drawText(uiFont_, linha.c_str(), 16, 40, 26, Color{0, 230, 255, 255});
    // Barra de energia (corrida)
    const float frac = p->stats.energiaMax > 0 ? p->stats.energia / p->stats.energiaMax : 0.0f;
    DrawRectangle(16, 74, 220, 8, Color{30, 30, 50, 200});
    DrawRectangle(16, 74, static_cast<int>(220 * frac), 8, Color{255, 60, 200, 230});
    const char* ajuda = "WASD mover | Shift correr | Espaço pular | Mouse câmera | Roda zoom | "
                        "Alt solta o cursor | F1 troca raça (teste)";
    fe::drawText(uiFont_, ajuda, 16, static_cast<float>(GetScreenHeight()) - 36, 20,
                 Color{200, 200, 220, 200});
}

void Game::draw() {
    BeginDrawing();
    // [jogabilidade] cena 3D em terceira pessoa
    ClearBackground(testScene_.skyColor());
    BeginMode3D(camera_.camera());
    testScene_.draw();
    for (const Entity& e : world_.entities()) characters_.draw(e);
    EndMode3D();
    drawGameplayHud();

    DrawFPS(12, 12);
    EndDrawing();
}

} // namespace warlock
