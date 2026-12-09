#include "Game.hpp"

#include <cmath>
#include <string>

#include "Assets.hpp"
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
}

Game::~Game() {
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
}

void Game::fixedUpdate(float /*dt*/) {}

void Game::draw() {
    BeginDrawing();
    ClearBackground(Color{8, 6, 20, 255});

    const float w = static_cast<float>(GetScreenWidth());
    const float h = static_cast<float>(GetScreenHeight());
    const float pulse = 0.6f + 0.4f * std::sin(elapsed_ * 2.0f);
    const Color neon{static_cast<unsigned char>(255 * pulse), 40, 200, 255};

    const char* title = "WarlockIron";
    const Vector2 ts = fe::measureText(uiFont_, title, 96);
    fe::drawText(uiFont_, title, (w - ts.x) * 0.5f, h * 0.35f, 96, neon);

    const char* sub = "Metrópole de neon: humanos, elfos, anões, orcs, androides e IAs";
    const Vector2 ss = fe::measureText(uiFont_, sub, 28);
    fe::drawText(uiFont_, sub, (w - ss.x) * 0.5f, h * 0.35f + 110, 28, Color{0, 230, 255, 255});

    DrawFPS(12, 12);
    EndDrawing();
}

} // namespace warlock
