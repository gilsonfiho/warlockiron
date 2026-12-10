#include "Game.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "Assets.hpp"
#include "Convert.hpp"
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

// [npcs] TEMP: áreas por distrito na cena de teste até o merge com a cidade
// (lá o ponto vem de CityLayout::randomWalkablePoint).
struct AreaTeste {
    const char* id;
    Vec3 centro;
    float meia;
};
constexpr AreaTeste kAreas[] = {
    {"centro_neon", {0.0f, 0.0f, 8.0f}, 9.0f},
    {"zona_industrial", {14.0f, 0.0f, -6.0f}, 8.0f},
    {"bosque_sintetico", {-10.0f, 0.0f, -4.0f}, 8.0f},
};

// Ponto livre (longe dos colliders da cena de teste) dentro da área do distrito.
Vec3 pontoTeste(const World& world, const std::string& distrito, Random& rng) {
    const AreaTeste* area = &kAreas[0];
    for (const auto& a : kAreas) {
        if (distrito == a.id) area = &a;
    }
    Vec3 p = area->centro;
    for (int tentativa = 0; tentativa < 40; ++tentativa) {
        p = area->centro + Vec3{rng.range(-area->meia, area->meia), 0.0f, rng.range(-area->meia, area->meia)};
        bool livre = true;
        for (const AABB& c : world.colliders()) {
            const AABB folga{c.min - Vec3{1.5f, 0.0f, 1.5f}, c.max + Vec3{1.5f, 0.0f, 1.5f}};
            if (folga.containsXZ(p)) livre = false;
        }
        if (livre) break;
    }
    return p;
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

    startGameplay();  // [jogabilidade]
    initNpcs();       // [npcs]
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
    // [npcs] Esc fecha o diálogo antes de fechar o jogo
    if (IsKeyPressed(KEY_ESCAPE) && conversa_.active()) {
        conversa_.end(npcs_);
        dialogueUi_.reset();
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        quit_ = true;
    }
    updateNpcs(dt);  // diálogo e tecla E (antes do input: pode travar o jogador)

    // [jogabilidade] input -> MoveInput (antes do passo fixo), câmera e animação
    if (IsKeyPressed(KEY_F1)) cyclePlayerRace();
    if (Entity* p = world_.player()) {
        MoveInput in = playerInput_.poll(camera_.yaw());
        if (conversa_.active()) in = MoveInput{};  // [npcs] parado durante o diálogo
        if (debugWalk_) {
            in.direcao = directionFromYaw(camera_.yaw());
            in.correr = std::fmod(elapsed_, 4.0f) > 1.5f;
            if (debugJump_) in.pular = in.pular || std::fmod(elapsed_, 1.9f) < dt;
            camera_.setYawPitch(camera_.yaw() + dt * 0.25f, camera_.pitch());
        }
        world_.setInput(p->id, in);
        camera_.update(dt, *p, world_);
    }
    for (const Entity& e : world_.entities()) {
        if (dentroDoRaio(e)) characters_.update(e, dt);  // [npcs] culling por distância
    }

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
    npcs_.update(world_, dt);  // [npcs] IA no mesmo passo fixo, antes da física
    world_.update(dt);  // [jogabilidade]
    alvoInteracao_ = conversa_.active() ? kInvalidEntity : interacao_.findTarget(world_, npcs_);  // [npcs]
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
    for (const Entity& e : world_.entities()) {
        if (dentroDoRaio(e)) characters_.draw(e);  // [npcs] culling por distância
    }
    EndMode3D();
    if (!conversa_.active()) drawGameplayHud();
    drawNpcUi();  // [npcs]

    DrawFPS(12, 12);
    debugCapture();  // [npcs]
    EndDrawing();
}

// ---------------------------------------------------------------------------
// [npcs] NPCs, interação e diálogo
// ---------------------------------------------------------------------------

void Game::initNpcs() {
    std::vector<std::string> erros;
    std::string err;
    if (!npcDb_.loadFromFile(data_.dataPath("npcs.json"), &err)) erros.push_back(err);
    dialogos_.loadDirectory(data_.dataPath("dialogos"), &erros);
    // Na integração com a cidade: [&](auto& d, Random& r) { return city.randomWalkablePoint(d, r); }
    Random rng(world_.seed() ^ 0x4E5043u);
    NpcSpawner::spawnAll(npcDb_, world_, npcs_,
                         [this](const std::string& d, Random& r) { return pontoTeste(world_, d, r); },
                         rng, &erros);
    for (const auto& e : erros) TraceLog(LOG_WARNING, "[npcs] %s", e.c_str());
}

void Game::updateNpcs(float dt) {
    if (conversa_.active()) {
        const int escolha = dialogueUi_.update(conversa_.session(), uiFont_, dt);
        if (escolha >= 0) conversa_.choose(static_cast<size_t>(escolha), npcs_);
        if (!conversa_.active()) camera_.setEnabled(true);
        return;
    }
    if (IsKeyPressed(KEY_E) && alvoInteracao_ != kInvalidEntity &&
        conversa_.begin(world_, npcs_, dialogos_, alvoInteracao_, &data_.faccoes, &flags_)) {
        dialogueUi_.reset();
        camera_.setEnabled(false);  // mouse livre para escolher opções
    }
}

bool Game::dentroDoRaio(const Entity& e) const {
    const Vector3 c = camera_.camera().position;
    const float dx = e.pos.x - c.x;
    const float dz = e.pos.z - c.z;
    return dx * dx + dz * dz <= distanciaDesenho_ * distanciaDesenho_;
}

void Game::drawNpcUi() const {
    const Camera3D& cam = camera_.camera();
    npcOverlay_.drawNames(uiFont_, cam, world_, npcs_, alvoInteracao_);
    if (!conversa_.active() && alvoInteracao_ != kInvalidEntity) {
        npcOverlay_.drawPrompt(uiFont_, cam, world_, alvoInteracao_);
    }
    if (conversa_.active()) {
        fe::DialogueUI::Header h;
        if (const NpcState* s = npcs_.find(conversa_.npc())) h.atitude = s->atitude;
        if (const RaceDef* r = data_.racas.find(conversa_.racaNpc())) {
            h.racaNpc = r->nome;
            h.corRaca = Color{r->cor[0], r->cor[1], r->cor[2], 255};
        }
        dialogueUi_.draw(conversa_.session(), uiFont_, h);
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
        camera_.setEnabled(false);  // mouse parado não mexe no enquadramento do print
        if (const char* id = std::getenv("WARLOCK_SHOT_NPC")) {
            for (NpcState& s : npcs_.npcs()) {
                if (s.def.id != id) continue;
                Entity* n = world_.get(s.entity);
                Entity* p = world_.player();
                if (!n || !p) break;
                p->pos = n->pos + Vec3{1.3f, 0.0f, -1.6f};
                p->yaw = yawFromDirection(n->pos - p->pos);
                camera_.reset(*p);
                camera_.setYawPitch(p->yaw + 0.45f, 0.3f);  // de lado: os dois aparecem
                if (std::getenv("WARLOCK_SHOT_DIALOGO") &&
                    conversa_.begin(world_, npcs_, dialogos_, s.entity, &data_.faccoes, &flags_)) {
                    dialogueUi_.reset();
                    camera_.setEnabled(false);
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
