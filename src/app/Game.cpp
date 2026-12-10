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

    loadCity(); // [cidade]
}

Game::~Game() {
    // [cidade] recursos de GPU precisam sair antes de fechar a janela.
    cityRenderer_.unload();
    env_.unload();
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

    // [cidade]
    if (IsKeyPressed(KEY_F2)) showColliders_ = !showColliders_;
    updateInspectCamera(dt);
    env_.update(dt, camera_);
}

void Game::fixedUpdate(float dt) { world_.update(dt); }

void Game::draw() {
    BeginDrawing();
    drawCityScene(); // [cidade]
    drawDistrictHud(); // [cidade]
    DrawFPS(12, 12);
    EndDrawing();
    debugCapture(); // [cidade]
}

// ---------------------------------------------------------------------------
// [cidade]
// ---------------------------------------------------------------------------
void Game::loadCity() {
    std::vector<std::string> erros;
    if (!data_.loadAll(assetsDir_, &erros)) {
        for (const auto& e : erros) TraceLog(LOG_WARNING, "DADOS: %s", e.c_str());
    }
    world_.setData(&data_);
    const uint64_t seed = data_.cidade.mundo.seed;
    world_.reset(seed);
    city_ = generateCity(seed, data_.cidade);
    city_.applyTo(world_);

    env_.load(data_.cidade.mundo.ambiente);
    env_.setStaticLights(&city_.luzes);
    cityRenderer_.load(assetsDir_, city_, data_.cidade, env_);

    rlSetClipPlanes(0.1, 2000.0);
    camera_.fovy = 55.0f;
    camera_.projection = CAMERA_PERSPECTIVE;
    camera_.up = {0, 1, 0};
    const Vec3 c = city_.spawnPoint();
    inspectCam_.reset({c.x, 0.0f, c.z}, 95.0f);
    inspectCam_.update(0.0f, camera_);
}

void Game::drawCityScene() {
    env_.drawSky(camera_);
    BeginMode3D(camera_);
    env_.beginFrame(camera_, elapsed_);
    cityRenderer_.draw(camera_, env_, elapsed_);
    if (showColliders_) cityRenderer_.drawColliders(camera_);
    env_.drawRain(camera_);
    EndMode3D();
}

void Game::drawDistrictHud() {
    // Temporário: nome do distrito sob a câmera.
    const District* d = city_.districtAt(fe::fromRl(camera_.position));
    if (!d) return;
    const Color neon = d->neon.empty() ? Color{0, 230, 255, 255}
                                       : Color{d->neon[0].r, d->neon[0].g, d->neon[0].b, 255};
    const float x = 12.0f;
    const float y = 42.0f;
    const Vector2 ts = fe::measureText(uiFont_, d->nome.c_str(), 30);
    DrawRectangleRounded({x - 6, y - 4, ts.x + 20, ts.y + 8}, 0.3f, 6, Color{8, 6, 20, 170});
    DrawRectangle(static_cast<int>(x - 6), static_cast<int>(y - 4), 4, static_cast<int>(ts.y + 8), neon);
    fe::drawText(uiFont_, d->nome.c_str(), x + 6, y, 30, neon);
    const char* dica = inspectCam_.livre() ? "Tab: órbita  |  botão direito + WASD/QE: voar  |  F2: colisões"
                                           : "Tab: câmera livre  |  F2: colisões";
    fe::drawText(uiFont_, dica, x, y + ts.y + 10, 18, Color{180, 180, 210, 200});
}

// [cidade] câmera de inspeção: remover quando a câmera em 3ª pessoa chegar.
void Game::updateInspectCamera(float dt) { inspectCam_.update(dt, camera_); }

// [cidade] Prints automáticos para documentação:
//   WARLOCK_CAM="px,py,pz,tx,ty,tz"  fixa a câmera
//   WARLOCK_SHOT="caminho.png"        salva a tela no frame 120 e fecha o jogo
void Game::debugCapture() {
    ++frame_;
    if (frame_ == 1) {
        if (const char* cam = std::getenv("WARLOCK_CAM")) {
            float v[6] = {};
            if (std::sscanf(cam, "%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) == 6) {
                inspectCam_.fix(camera_, {v[0], v[1], v[2]}, {v[3], v[4], v[5]});
            }
        }
    }
    const char* shot = std::getenv("WARLOCK_SHOT");
    if (shot && frame_ == 120) {
        Image img = LoadImageFromScreen();
        ExportImage(img, shot);
        UnloadImage(img);
        quit_ = true;
    }
}

} // namespace warlock
