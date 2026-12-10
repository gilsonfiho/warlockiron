#include "Game.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "Assets.hpp"
#include "Convert.hpp"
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

// [npcs] TEMP: áreas planas de teste por distrito até o merge com a cidade
// (lá o ponto vem de CityLayout::randomWalkablePoint).
struct AreaTeste {
    const char* id;
    Vec3 centro;
    float meia;
    Color cor;
};
constexpr AreaTeste kAreas[] = {
    {"centro_neon", {0.0f, 0.0f, 0.0f}, 10.0f, Color{255, 46, 196, 255}},
    {"zona_industrial", {26.0f, 0.0f, 0.0f}, 10.0f, Color{255, 150, 40, 255}},
    {"bosque_sintetico", {-26.0f, 0.0f, 0.0f}, 10.0f, Color{60, 255, 150, 255}},
};

Vec3 pontoTeste(const std::string& distrito, Random& rng) {
    for (const auto& a : kAreas) {
        if (distrito == a.id) {
            const float m = a.meia - 3.0f;
            return a.centro + Vec3{rng.range(-m, m), 0.0f, rng.range(-m, m)};
        }
    }
    return {rng.range(-5.0f, 5.0f), 0.0f, rng.range(-5.0f, 5.0f)};
}
// [npcs] fim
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

    initNpcs();  // [npcs]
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
    // [npcs] Esc fecha o diálogo antes de fechar o jogo
    if (IsKeyPressed(KEY_ESCAPE) && conversa_.active()) {
        conversa_.end(npcs_);
        dialogueUi_.reset();
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        quit_ = true;
    }
    updateNpcs(dt);
}

void Game::fixedUpdate(float dt) {
    // [npcs] jogador travado durante o diálogo; IA no mesmo passo fixo
    world_.setInput(world_.playerId(), conversa_.active() ? MoveInput{} : inputJogador_);
    inputJogador_.pular = false;
    npcs_.update(world_, dt);
    world_.update(dt);
    alvoInteracao_ = conversa_.active() ? kInvalidEntity : interacao_.findTarget(world_, npcs_);
    // [npcs] fim
}

void Game::draw() {
    BeginDrawing();
    ClearBackground(Color{8, 6, 20, 255});

    // [npcs]
    BeginMode3D(camera_);
    drawNpcScene();
    EndMode3D();
    drawNpcUi();
    // [npcs] fim

    const char* title = "WarlockIron";
    fe::drawText(uiFont_, title, 20.0f, 14.0f, 34.0f, Color{255, 46, 196, 255});
    DrawFPS(GetScreenWidth() - 90, 12);

    debugCapture();  // [npcs]
    EndDrawing();
}

// ---------------------------------------------------------------------------
// [npcs] NPCs, interação e diálogo
// ---------------------------------------------------------------------------

void Game::initNpcs() {
    std::vector<std::string> erros;
    data_.loadAll(assetsDir_, &erros);
    world_.setData(&data_);
    std::string err;
    if (!npcDb_.loadFromFile(data_.dataPath("npcs.json"), &err)) erros.push_back(err);
    dialogos_.loadDirectory(data_.dataPath("dialogos"), &erros);

    // [npcs] TEMP: chão plano de teste e jogador simples até as features de
    // cidade e jogabilidade entrarem.
    world_.setBounds(AABB{{-38.0f, 0.0f, -14.0f}, {38.0f, 50.0f, 14.0f}});
    const char* raca = std::getenv("WARLOCK_RACA");
    world_.spawnCharacter("Rook", raca ? raca : "humano", EntityKind::Player, {0.0f, 0.0f, -8.0f});
    camera_.up = Vector3{0.0f, 1.0f, 0.0f};
    camera_.fovy = 55.0f;
    camera_.projection = CAMERA_PERSPECTIVE;
    // [npcs] fim TEMP

    // Na integração com a cidade: [&](auto& d, Random& r) { return city.randomWalkablePoint(d, r); }
    Random rng(world_.seed() ^ 0x4E5043u);
    NpcSpawner::spawnAll(npcDb_, world_, npcs_, pontoTeste, rng, &erros);
    for (const auto& e : erros) TraceLog(LOG_WARNING, "[npcs] %s", e.c_str());
}

void Game::updateNpcs(float dt) {
    if (conversa_.active()) {
        const int escolha = dialogueUi_.update(conversa_.session(), uiFont_, dt);
        if (escolha >= 0) conversa_.choose(static_cast<size_t>(escolha), npcs_);
        inputJogador_ = MoveInput{};
    } else {
        // [npcs] TEMP: WASD provisório (a feature de jogabilidade substitui)
        Vec3 dir;
        if (IsKeyDown(KEY_W)) dir.z += 1.0f;
        if (IsKeyDown(KEY_S)) dir.z -= 1.0f;
        if (IsKeyDown(KEY_A)) dir.x += 1.0f;
        if (IsKeyDown(KEY_D)) dir.x -= 1.0f;
        inputJogador_.direcao = normalizeXZ(dir);
        inputJogador_.correr = IsKeyDown(KEY_LEFT_SHIFT);
        inputJogador_.pular = inputJogador_.pular || IsKeyPressed(KEY_SPACE);
        // [npcs] fim TEMP

        if (IsKeyPressed(KEY_E) && alvoInteracao_ != kInvalidEntity &&
            conversa_.begin(world_, npcs_, dialogos_, alvoInteracao_, &data_.faccoes, &flags_)) {
            dialogueUi_.reset();
        }
    }

    // [npcs] TEMP: câmera seguindo o jogador por trás
    if (const Entity* p = world_.player()) {
        const Vector3 alvo = fe::toRl(p->pos + Vec3{0.0f, 1.3f, 0.0f});
        const Vector3 pos = fe::toRl(p->pos + Vec3{0.0f, 4.2f, -7.5f});
        const float k = 1.0f - std::exp(-8.0f * dt);
        camera_.target = Vector3{camera_.target.x + (alvo.x - camera_.target.x) * k,
                                 camera_.target.y + (alvo.y - camera_.target.y) * k,
                                 camera_.target.z + (alvo.z - camera_.target.z) * k};
        camera_.position = Vector3{camera_.position.x + (pos.x - camera_.position.x) * k,
                                   camera_.position.y + (pos.y - camera_.position.y) * k,
                                   camera_.position.z + (pos.z - camera_.position.z) * k};
    }
}

void Game::drawNpcScene() const {
    // [npcs] TEMP: chão de teste (a feature de cidade substitui)
    DrawPlane(Vector3{0.0f, -0.02f, 0.0f}, Vector2{80.0f, 32.0f}, Color{12, 12, 26, 255});
    for (const auto& a : kAreas) {
        const Color piso{static_cast<unsigned char>(a.cor.r / 9), static_cast<unsigned char>(a.cor.g / 9),
                         static_cast<unsigned char>(a.cor.b / 9), 255};
        DrawPlane(fe::toRl(a.centro + Vec3{0.0f, -0.01f, 0.0f}), Vector2{a.meia * 2, a.meia * 2}, piso);
        const Color linha{a.cor.r, a.cor.g, a.cor.b, 40};
        for (float t = -a.meia; t <= a.meia + 0.01f; t += 2.0f) {
            DrawLine3D(fe::toRl(a.centro + Vec3{t, 0.0f, -a.meia}), fe::toRl(a.centro + Vec3{t, 0.0f, a.meia}), linha);
            DrawLine3D(fe::toRl(a.centro + Vec3{-a.meia, 0.0f, t}), fe::toRl(a.centro + Vec3{a.meia, 0.0f, t}), linha);
        }
        for (float sx : {-1.0f, 1.0f}) {
            for (float sz : {-1.0f, 1.0f}) {
                const Vector3 b = fe::toRl(a.centro + Vec3{sx * a.meia, 0.0f, sz * a.meia});
                DrawCylinder(b, 0.12f, 0.12f, 4.0f, 8, a.cor);
                DrawCylinder(b, 0.35f, 0.35f, 4.0f, 8, Color{a.cor.r, a.cor.g, a.cor.b, 35});
            }
        }
    }

    // [npcs] TEMP: trocar por CharacterRenderer::draw
    for (const Entity& e : world_.entities()) fe::drawCharacterPlaceholder(e, data_.racas, elapsed_);
    // [npcs] fim TEMP
}

void Game::drawNpcUi() const {
    npcOverlay_.drawNames(uiFont_, camera_, world_, npcs_, alvoInteracao_);
    if (!conversa_.active() && alvoInteracao_ != kInvalidEntity) {
        npcOverlay_.drawPrompt(uiFont_, camera_, world_, alvoInteracao_);
    }
    if (conversa_.active()) {
        fe::DialogueUI::Header h;
        if (const NpcState* s = npcs_.find(conversa_.npc())) h.atitude = s->atitude;
        if (const RaceDef* r = data_.racas.find(conversa_.racaNpc())) {
            h.racaNpc = r->nome;
            h.corRaca = Color{r->cor[0], r->cor[1], r->cor[2], 255};
        }
        dialogueUi_.draw(conversa_.session(), uiFont_, h);
    } else {
        // [npcs] TEMP: ajuda de controles do protótipo
        fe::drawText(uiFont_, "WASD mover   Shift correr   Espaço pular   E falar   Esc sair", 20.0f,
                     static_cast<float>(GetScreenHeight()) - 36.0f, 20.0f, Color{150, 160, 190, 200});
    }
}

// Depuração: WARLOCK_SHOT=<arquivo.png> tira um print aos WARLOCK_SHOT_TEMPO
// segundos (padrão 5) e fecha. WARLOCK_SHOT_NPC=<id> põe o jogador diante do
// NPC; WARLOCK_SHOT_DIALOGO=1 abre a conversa com ele.
void Game::debugCapture() {
    static const char* arquivo = std::getenv("WARLOCK_SHOT");
    if (!arquivo) return;
    static bool posicionado = false;
    if (!posicionado && elapsed_ > 0.3f) {
        posicionado = true;
        if (const char* id = std::getenv("WARLOCK_SHOT_NPC")) {
            for (NpcState& s : npcs_.npcs()) {
                if (s.def.id != id) continue;
                Entity* n = world_.get(s.entity);
                Entity* p = world_.player();
                if (!n || !p) break;
                p->pos = n->pos + Vec3{0.6f, 0.0f, -2.0f};
                p->yaw = yawFromDirection(n->pos - p->pos);
                camera_.position = fe::toRl(p->pos + Vec3{0.0f, 4.2f, -7.5f});
                camera_.target = fe::toRl(p->pos + Vec3{0.0f, 1.3f, 0.0f});
                if (std::getenv("WARLOCK_SHOT_DIALOGO") &&
                    conversa_.begin(world_, npcs_, dialogos_, s.entity, &data_.faccoes, &flags_)) {
                    dialogueUi_.reset();
                }
                break;
            }
        }
    }
    const char* tempo = std::getenv("WARLOCK_SHOT_TEMPO");
    if (elapsed_ >= (tempo ? static_cast<float>(std::atof(tempo)) : 5.0f)) {
        rlDrawRenderBatchActive();
        Image img = LoadImageFromScreen();
        // Com escala de tela do Windows (HiDPI) o buffer vem maior que a área
        // desenhada, que fica no canto inferior esquerdo: recorta só ela.
        if (img.width > GetScreenWidth() || img.height > GetScreenHeight()) {
            ImageCrop(&img, Rectangle{0.0f, static_cast<float>(img.height - GetScreenHeight()),
                                      static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())});
        }
        ExportImage(img, arquivo);
        UnloadImage(img);
        quit_ = true;
    }
}
// [npcs] fim

} // namespace warlock
