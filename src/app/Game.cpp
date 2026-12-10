#include "Game.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "Assets.hpp"
#include "Convert.hpp"
#include "city/CityGenerator.hpp"
#include "core/Version.hpp"
#include "rlgl.h"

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

    startGameplay();  // [jogabilidade] (carrega a cidade antes de criar o jogador)
}

Game::~Game() {
    // Recursos de GPU antes de fechar a janela.
    characters_.unload();    // [jogabilidade]
    cityRenderer_.unload();  // [cidade]
    env_.unload();           // [cidade]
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

    // [cidade] depuração: F2 mostra colisões, F3 alterna a câmera de inspeção
    if (IsKeyPressed(KEY_F2)) showColliders_ = !showColliders_;
    if (IsKeyPressed(KEY_F3)) {
        inspecting_ = !inspecting_;
        inspectView_ = camera_.camera();
        inspectCam_.reset(inspectView_.target, 95.0f);
        camera_.setCursorLocked(!inspecting_);
        camera_.setEnabled(!inspecting_);
    }
    if (inspecting_) inspectCam_.update(dt, inspectView_);

    // [jogabilidade] input -> MoveInput (antes do passo fixo), câmera e animação
    if (IsKeyPressed(KEY_F1)) cyclePlayerRace();
    if (Entity* p = world_.player()) {
        MoveInput in = inspecting_ ? MoveInput{} : playerInput_.poll(camera_.yaw());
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

    env_.update(dt, activeCamera());  // [cidade] chuva em volta da câmera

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
    world_.setData(&data_);
    characters_.load(assetsDir_, data_.racas);

    loadCity();  // [cidade] reseta o mundo, registra colliders e limites

    const char* raca = std::getenv("WARLOCK_DEBUG_RACE");
    world_.spawnCharacter("Viajante", raca ? raca : "humano", EntityKind::Player, city_.spawnPoint());
    spawnRaceLineup();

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
    // [cidade] WARLOCK_CAM="px,py,pz,tx,ty,tz" fixa uma câmera de inspeção (prints).
    if (const char* cam = std::getenv("WARLOCK_CAM")) {
        float v[6] = {};
        if (std::sscanf(cam, "%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) {
            inspecting_ = true;
            inspectView_.fovy = 60.0f;
            inspectView_.projection = CAMERA_PERSPECTIVE;
            inspectCam_.fix(inspectView_, {v[0], v[1], v[2]}, {v[3], v[4], v[5]});
        }
    }
}

// TEMPORÁRIO: fila com todas as raças na calçada perto do spawn, para comparar
// modelos sob a iluminação da cidade. Sai quando os NPCs chegarem.
void Game::spawnRaceLineup() {
    const Entity* p = world_.player();
    if (!p) return;
    Random rng(7);
    for (const RaceDef& r : data_.racas.all()) {
        Vec3 pos = city_.randomWalkablePoint("centro_neon", rng);
        for (int i = 0; i < 40 && distanceXZ(pos, p->pos) > 30.0f; ++i) {
            pos = city_.randomWalkablePoint("centro_neon", rng);
        }
        world_.spawnCharacter(r.nome, r.id, EntityKind::Npc, pos, rng.range(0.0f, 2.0f * kPi));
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
                        "Alt solta o cursor | F1 troca raça (teste) | F3 câmera livre";
    fe::drawText(uiFont_, ajuda, 16, static_cast<float>(GetScreenHeight()) - 36, 20,
                 Color{200, 200, 220, 200});
}

void Game::draw() {
    BeginDrawing();
    drawCityScene();     // [cidade] céu, cidade, personagens, chuva
    drawGameplayHud();   // [jogabilidade]
    drawDistrictHud();   // [cidade]
    DrawFPS(12, 12);
    EndDrawing();
}

// [cidade] ------------------------------------------------------------------
void Game::loadCity() {
    const uint64_t seed = data_.cidade.mundo.seed;
    world_.reset(seed);
    city_ = generateCity(seed, data_.cidade);
    city_.applyTo(world_);

    env_.load(data_.cidade.mundo.ambiente);
    env_.setStaticLights(&city_.luzes);
    cityRenderer_.load(assetsDir_, city_, data_.cidade, env_);
    characters_.setShader(env_.litShader());
    rlSetClipPlanes(0.1, 2000.0);

    inspectView_ = camera_.camera();
    const Vec3 c = city_.spawnPoint();
    inspectCam_.reset({c.x, 0.0f, c.z}, 95.0f);
}

const Camera3D& Game::activeCamera() const {
    return inspecting_ ? inspectView_ : camera_.camera();
}

void Game::drawCityScene() {
    const Camera3D& cam = activeCamera();
    env_.drawSky(cam);
    BeginMode3D(cam);
    env_.beginFrame(cam, elapsed_);
    cityRenderer_.draw(cam, env_, elapsed_);
    env_.setEmissive(0.0f);
    for (const Entity& e : world_.entities()) characters_.draw(e);  // [jogabilidade]
    if (showColliders_) cityRenderer_.drawColliders(cam);
    env_.drawRain(cam);
    EndMode3D();
}

void Game::drawDistrictHud() const {
    // Temporário: nome do distrito sob a câmera (canto superior direito).
    const District* d = city_.districtAt(fe::fromRl(activeCamera().position));
    if (!d) return;
    const Color neon = d->neon.empty() ? Color{0, 230, 255, 255}
                                       : Color{d->neon[0].r, d->neon[0].g, d->neon[0].b, 255};
    const Vector2 ts = fe::measureText(uiFont_, d->nome.c_str(), 30);
    const float x = static_cast<float>(GetScreenWidth()) - ts.x - 28.0f;
    const float y = 14.0f;
    DrawRectangleRounded({x - 10, y - 4, ts.x + 22, ts.y + 8}, 0.3f, 6, Color{8, 6, 20, 170});
    DrawRectangle(static_cast<int>(x - 10), static_cast<int>(y - 4), 4, static_cast<int>(ts.y + 8), neon);
    fe::drawText(uiFont_, d->nome.c_str(), x, y, 30, neon);
}

} // namespace warlock
