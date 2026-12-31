#include "Game.hpp"
#include "campaign/ArenaFx.hpp"  // [chefe]

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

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
    bench_ = std::getenv("WARLOCK_DEBUG_BENCH") != nullptr;  // [arcano] mede FPS sem vsync
    SetConfigFlags(FLAG_MSAA_4X_HINT | (bench_ ? 0u : FLAG_VSYNC_HINT) | FLAG_WINDOW_RESIZABLE);
    const std::string title = std::string(kGameName) + " " + kVersion;
    InitWindow(kWindowWidth, kWindowHeight, title.c_str());
    SetTargetFPS(bench_ ? 0 : 60);
    SetExitKey(KEY_NULL);
    InitAudioDevice();  // [interface] sons da UI e volume geral

    assetsDir_ = fe::findAssetsDir(WARLOCK_SOURCE_ASSETS);
    uiFont_ = fe::loadUiFont(assetsDir_ + "/fonts/ui.ttf", 64);
    ownsFont_ = uiFont_.texture.id != GetFontDefault().texture.id;

    readDebugEnv();   // [jogabilidade]
    loadContent();    // [jogabilidade] [cidade] [npcs]
    initInterface();  // [interface] abre no menu principal (ou na tela de depuração)
    initAudio();      // [audio]
}

Game::~Game() {
    // Recursos de GPU antes de fechar a janela.
    audio_.unload();         // [audio]
    itemIcons_.unload();     // [inventario]
    previaPersonagem_.unload();  // [roupas]
    epilogo_.close();        // [finais] imagem na GPU
    shutdownInterface();     // [interface]
    characters_.unload();    // [jogabilidade]
    soproFx_.unload();       // [sopro]
    montariasFx_.unload();   // [montarias]
    bauFx_.unload();         // [comercio]
    arcano_.unload();        // [arcano]
    interioresFx_.unload();  // [interiores]
    cityRenderer_.unload();  // [cidade]
    eldoriaRenderer_.unload();  // [eldoria] senão descarrega depois do CloseWindow e quebra ao sair
    env_.unload();           // [cidade]
    if (ownsFont_) fe::unloadUiFont(uiFont_);
    if (IsAudioDeviceReady()) CloseAudioDevice();
    CloseWindow();
}

int Game::run() {
    while (!WindowShouldClose() && !quit_ && !flow_.quitRequested()) {
        const float dt = quadros_ <= 0 ? GetFrameTime() : elapsed_ < debugShotTime_ - 1.0f ? 0.1f : 1.0f / 30.0f;
        update(dt);

        accumulator_ += dt;
        if (accumulator_ > 0.25) accumulator_ = 0.25; // evita espiral após travadas
        while (accumulator_ >= kFixedStep) {
            fixedUpdate(static_cast<float>(kFixedStep));
            accumulator_ -= kFixedStep;
        }

        draw();
        debugFrames();
    }
    // [interface] autosave ao fechar a janela no meio do jogo
    if (flow_.inGame() && world_.player() && debugShot_.empty()) saveGame(nullptr);
    return 0;
}

void Game::update(float dt) {
    elapsed_ += std::min(dt, 0.1f);  // o primeiro quadro (carregamento) não conta como tempo de tela
    const bool noPrologo = historiaNaTela();  // [campanha] a tecla que o fecha não vale para o jogo neste quadro
    // [interface] Esc: fecha o diálogo, senão navega entre as telas (jogo <-> pausa...)
    if (IsKeyPressed(KEY_ESCAPE) && !noPrologo) {
        if (portalMenu_) {  // [portais] Esc fecha o menu de destinos
            portalMenu_ = false;
        } else if (conversa_.active()) {
            conversa_.end(npcs_);
            dialogueUi_.reset();
        } else if (ficha_.isOpen()) {  // [progressao] Esc fecha a ficha
            ficha_.close();
        } else if (habilidadesUi_.isOpen()) {  // [habilidades]
            habilidadesUi_.close();
        } else if (flow_.current() == Screen::Inventario && !glossarioAberto_ && !diarioAberto_ && !negociando_ && inventarioUi_.escape()) {
            // [inventario] Esc fechou a confirmação, o divisor de pilha ou a busca
        } else {
            handleEscape();
        }
    }
    updateInterface(std::min(dt, 0.1f));  // [interface] menus, HUD e ações das telas
    const bool jogando = flow_.gameplayActive() && !noPrologo && !historiaNaTela();
    if (jogando) updateRealms(dt);  // [eldoria] travessia dos portais

    if (jogando) {
        debugNpcs();
        debugCombat();  // [combate]
        debugLoot();    // [#95]
        updateNpcs(dt);  // diálogo e tecla E (antes do input: pode travar o jogador)
        updateComercio();  // [comercio]
        updateInteriores();  // [interiores]

        // [cidade] depuração: F2 mostra colisões, F4 alterna a câmera de inspeção
        if (IsKeyPressed(KEY_F2)) showColliders_ = !showColliders_;
        if (IsKeyPressed(KEY_F4)) {
            inspecting_ = !inspecting_;
            inspectView_ = camera_.camera();
            inspectCam_.reset(inspectView_.target, 95.0f);
        }
        if (inspecting_) inspectCam_.update(dt, inspectView_);
        // [progressao] C abre/fecha a tela de personagem
        if (IsKeyPressed(KEY_C) && !conversa_.active()) {
            habilidadesUi_.close();
            if (ficha_.isOpen()) ficha_.close();
            else ficha_.open();
        }
        // [habilidades] K abre/fecha a tela de habilidades
        if (IsKeyPressed(KEY_K) && !conversa_.active()) {
            ficha_.close();
            if (habilidadesUi_.isOpen()) habilidadesUi_.close();
            else habilidadesUi_.open();
        }
    }

    // [jogabilidade] input -> MoveInput (antes do passo fixo), câmera e animação.
    // [interface] menus, pausa e diálogo bloqueiam o movimento e soltam o cursor.
    const bool controla = jogando && !conversa_.active() && !inspecting_ && !telaPersonagemAberta() && !realm_.traveling() && !portalMenu_;
    camera_.setCursorLocked(jogando && !inspecting_ && !conversa_.active() && !telaPersonagemAberta() && !portalMenu_);
    camera_.setEnabled(controla);
    if (jogando) updateDriving(dt, controla);  // [pilotar] F entra/sai; dirigindo, guia e segue o veículo
    if (Entity* p = world_.player(); p && flow_.inGame() && !conduzindo_.active()) {
        MoveInput in = controla ? playerInput_.poll(camera_.yaw()) : MoveInput{};
        // [combate] clique esquerdo golpeia na direção da câmera; caído não faz nada.
        // [golpes] direito = golpe forte (chute; no ar, voadora). O clique fica
        // guardado um instante para emendar combos sem esperar a recarga exata.
        if (!p->combate.vivo) in = MoveInput{};
        else if (controla && !p->montaria.ativa() && (playerInput_.attackPressed() || playerInput_.heavyPressed())) {
            golpePedido_ = true;
            golpeEntrada_ = playerInput_.heavyPressed() ? AttackInput::Forte : AttackInput::Leve;
            golpeBuffer_ = world_.data() ? world_.data()->combate.golpesRegras.bufferEntrada : 0.3f;
        }
        // [habilidades] teclas 1 a 4
        if (p->combate.vivo && controla && !p->montaria.ativa()) {
            for (int k = 0; k < 4; ++k) {
                if (IsKeyPressed(KEY_ONE + k)) habilidadePedida_ = k;
            }
        }
        if (!arena_ && interior_ < 0) updateMontarias(dt, controla, &in);  // [montarias] H monta/desmonta, N troca; sem golpes montado
        if (interior_ < 0) updateSopro(controla);  // [sopro]
        if (debugWalk_ && jogando) {
            in.direcao = directionFromYaw(camera_.yaw());
            in.correr = std::fmod(elapsed_, 4.0f) > 1.5f;
            if (debugJump_) in.pular = in.pular || std::fmod(elapsed_, 1.9f) < dt;
            camera_.setYawPitch(camera_.yaw() + dt * 0.25f, camera_.pitch());
        }
        static const bool debugAgacha = std::getenv("WARLOCK_DEBUG_AGACHAR") != nullptr;  // [#168] prints
        if (debugAgacha && jogando) in.descer = true;
        world_.setInput(p->id, in);
        if (!flow_.simulationPaused()) camera_.update(dt, *p, world_);
    }
    if (!flow_.simulationPaused()) {
        for (const Entity& e : world_.entities()) {
            if (dentroDoRaio(e)) {
                characters_.update(e, dt);  // [npcs] culling por distância
                montariasFx_.update(e, dt);  // [montarias]
            }
        }
        updateSoproFx(dt);  // [sopro]
        projeteisFx_.update(dt, combat_.projectiles(), world_);  // [#124] flechas
        combatFx_.update(dt);             // [combate] números de dano e flashes
        habilidadeFx_.update(dt, world_, data_.habilidades);  // [habilidades]
        trafficFx_.update(dt, traffic_);  // [veiculos]
        env_.update(dt, activeCamera());  // [cidade] chuva em volta da câmera
        updateArcano(dt);                 // [arcano]
    }
    updateAudio(std::min(dt, 0.1f));  // [audio] trilha, ambiente, passos
    debugScreenshot();
}

void Game::fixedUpdate(float dt) {
    if (flow_.simulationPaused() || (flow_.inGame() && historiaNaTela())) return;  // [interface] pausa e prólogo congelam o mundo
    npcs_.update(world_, dt);  // [npcs] IA no mesmo passo fixo, antes da física
    // [combate] golpe do jogador, recargas e renascimento antes da física
    if (golpePedido_) {
        bool golpeou = false;
        if (const Entity* p = world_.player()) {
            const float mira = camera_.yaw();
            combat_.attack(world_, p->id, &mira, &golpeou, golpeEntrada_);
            if (golpeou && p->combate.faltaSoltar <= 0.0f) audioSwing(p->id);  // [audio] flecha soa ao soltar (#124)
        }
        golpeBuffer_ -= dt;
        if (golpeou || golpeBuffer_ <= 0.0f) golpePedido_ = false;  // [golpes] buffer de entrada
    }
    // [habilidades] tecla pedida, recargas, bônus e passivas
    if (habilidadePedida_ >= 0) {
        if (const Entity* p = world_.player()) {
            const float mira = camera_.yaw();
            const AbilityResult r = habilidades_.useSlot(world_, combat_, p->id, habilidadePedida_, &mira);
            if (r == AbilityResult::Ok) audioSwing(p->id);  // [audio]
            else if (r == AbilityResult::SemEnergia) combatFx_.pushNotice(p->pos, "Sem energia", {});
            else if (r == AbilityResult::Bloqueada) {
                const auto* a = AbilitySystem::loadout(world_, *p)[static_cast<size_t>(habilidadePedida_)];
                combatFx_.pushNotice(p->pos, a->nome, {"Libera no nível " + std::to_string(a->nivel)});
            }
        }
        habilidadePedida_ = -1;
    }
    // [inventario] habilidades de consumíveis (buff, cura gradual, granada) e recarga entre usos
    inventario_.tick(dt);
    if (!habilidadesItem_.empty()) {
        if (const Entity* p = world_.player()) {
            const float mira = camera_.yaw();
            for (const std::string& id : habilidadesItem_) habilidades_.use(world_, combat_, p->id, id, &mira);
        }
        habilidadesItem_.clear();
    }
    habilidades_.update(world_, dt);
    fixedSopro(dt);     // [sopro]
    combat_.update(world_, dt);
    fixedDriving(dt);   // [pilotar] antes da física: o jogador vai junto com o veículo
    world_.update(dt);  // [jogabilidade]
    updateAreas(dt);    // [areas] depois da física: a barreira tem a última palavra
    traffic_.update(dt, &world_);  // [veiculos] depois da física: empurra quem encostou
    handleCombatEvents();  // [combate]
    updateMobs(dt);        // [mobs] corpos somem, vagas renascem, recompensas
    if (!arena_) updateRifts(dt);  // [fendas] timer, ondas e recompensa dos eventos de fenda
    updateChefe(dt);       // [chefe] câmara, fases e golpes do chefe
    alvoInteracao_ = conversa_.active() ? kInvalidEntity : interacao_.findTarget(world_, npcs_);  // [npcs]
    // [chao] itens caídos envelhecem e o mais perto do jogador vira alvo do E
    const InventoryConfig& inv = data_.itens.config();
    placeColetaveis();  // [coletaveis]
    chao_.update(dt, inv.duracaoChao);
    const Entity* jogador = world_.player();
    const GroundItem* g = jogador && jogador->combate.vivo && !conversa_.active()
                              ? chao_.nearest(jogador->pos, inv.raioColeta, world_.playerId()) : nullptr;
    alvoChao_ = g ? g->id : 0;
    // [pilotar] dirigindo não fala nem pega itens; a pé, o veículo mais perto vira alvo do F
    alvoVeiculo_ = 0;
    if (conduzindo_.active()) {
        alvoInteracao_ = kInvalidEntity;
        alvoChao_ = 0;
    } else if (jogador && jogador->combate.vivo && !jogador->montaria.ativa() && !conversa_.active() && traffic_.defs()) {  // [montarias] montado não entra em veículo
        if (const Vehicle* v = traffic_.nearest(jogador->pos, traffic_.defs()->alcanceEntrar())) alvoVeiculo_ = v->id;
    }
}

// [jogabilidade] ------------------------------------------------------------
void Game::readDebugEnv() {
    // [inventario] WARLOCK_DEBUG_RES=1280x720 muda o tamanho da janela (prints de interface)
    if (const char* res = std::getenv("WARLOCK_DEBUG_RES")) {
        int w = 0, h = 0;
        if (std::sscanf(res, "%dx%d", &w, &h) == 2 && w > 320 && h > 240) SetWindowSize(w, h);
    }
    if (const char* raca = std::getenv("WARLOCK_DEBUG_RACE")) debugRace_ = raca;
    if (const char* classe = std::getenv("WARLOCK_DEBUG_CLASSE")) debugClasse_ = classe;  // [classes]
    if (const char* shot = std::getenv("WARLOCK_DEBUG_SHOT")) debugShot_ = shot;
    if (const char* t = std::getenv("WARLOCK_DEBUG_SHOT_TIME")) debugShotTime_ = static_cast<float>(std::atof(t));
    if (const char* walk = std::getenv("WARLOCK_DEBUG_WALK")) {
        debugWalk_ = true;
        debugJump_ = std::string(walk) == "2";  // 2 = anda e pula
    }
    if (const char* m = std::getenv("WARLOCK_DEBUG_MONTARIA")) debugMontaria_ = m;  // [montarias]
    if (const char* a = std::getenv("WARLOCK_DEBUG_VOO")) debugVoo_ = static_cast<float>(std::atof(a));
    if (const char* q = std::getenv("WARLOCK_DEBUG_QUADROS")) quadros_ = std::max(0, std::atoi(q));
    debugLineup_ = std::getenv("WARLOCK_DEBUG_MONTARIAS") != nullptr;
}

void Game::loadContent() {
    std::vector<std::string> erros;
    data_.loadAll(assetsDir_, &erros);
    world_.setData(&data_);
    npcs_.setCombat(&combat_);  // [combate] NPCs hostis perseguem e atacam
    characters_.load(assetsDir_, data_.racas);
    itemIcons_.setAssetsDir(assetsDir_);  // [inventario]
    characters_.setMobs(&data_.mobs);  // [mobs] visual dos mobs (modelo, escala e tinta)
    mobs_.setData(&data_.mobs, &data_.drops);
    mobs_.setPity(&dropPity_);  // [#95]
    glossario_.setVisitedRealms(&realm_.visitedRealms());  // [eldoria]
    mobs_.setPointFn([this](const std::string& d, Random& r) { return layout().randomWalkablePoint(d, r); });
    // [cidade] iluminação compartilhada pela cidade e pelos personagens
    env_.load(data_.cidade.mundo.ambiente);
    characters_.setShader(env_.litShader());
    montariasFx_.load(assetsDir_, data_.montarias);  // [montarias]
    soproFx_.load();  // [sopro]
    bauFx_.load(assetsDir_, env_.litShader());  // [comercio]
    montariasFx_.setShader(env_.litShader());
    rlSetClipPlanes(0.1, 2000.0);
    // [npcs] banco de NPCs e diálogos
    std::string err;
    if (!npcDb_.loadFromFile(data_.dataPath("npcs.json"), &err)) erros.push_back(err);
    dialogos_.loadDirectory(data_.dataPath("dialogos"), &erros);
    initMissoes();  // [missoes]
    initCampanha(erros);  // [campanha]
    for (const auto& e : erros) TraceLog(LOG_WARNING, "%s", e.c_str());
}

// Recebe cópias de propósito: quem chama pode passar campos do jogador antigo,
// que deixam de existir assim que ele sai do mundo (era o bug do Continuar).
void Game::spawnPlayer(std::string nome, std::string raca, std::string classe, Vec3 pos, float yaw) {
    if (const Entity* old = world_.player()) {
        characters_.forget(old->id);
        world_.remove(old->id);
    }
    world_.spawnCharacter(nome, raca, EntityKind::Player, pos, yaw, "", classe);
    setupPlayerCamera();
}

void Game::setupPlayerCamera() {
    Entity* p = world_.player();
    if (!p) return;
    camera_.reset(*p);
    camera_.setYawPitch(p->yaw, 0.32f);
    if (const char* yawEnv = std::getenv("WARLOCK_DEBUG_YAW")) {
        camera_.setYawPitch(static_cast<float>(std::atof(yawEnv)), 0.25f);
    }
    if (const char* dist = std::getenv("WARLOCK_DEBUG_DIST")) {
        camera_.settings().distanciaInicial = static_cast<float>(std::atof(dist));
    }
    camera_.resetZoom();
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

void Game::draw() {
    BeginDrawing();
    drawInterface();  // [interface] escolhe o que desenhar conforme a tela (cena, HUD, menus)
    EndDrawing();
}

// [cidade] ------------------------------------------------------------------
void Game::buildWorld(uint64_t seed) {
    seedCidade_ = seed;  // [portais] o Nexo continua existindo (e com portais) quando se está em Eldoria
    resetDriving();  // [pilotar]
    forgetArena();   // [chefe]
    conversa_.end(npcs_);
    dialogueUi_.reset();
    for (const Entity& e : world_.entities()) characters_.forget(e.id);
    const RealmDef* mundo = data_.mundos.findOrInitial(realm_.current());
    if (mundo) realm_.setCurrent(mundo->id);
    const std::string mundoId = mundo ? mundo->id : std::string("nexo");
    const bool arcana = emEldoria();
    const uint64_t seedMundo = arcana ? (mundo->seed ? mundo->seed : data_.eldoria.seed) : seed;
    world_.reset(seedMundo);
    loadRealmScenery();
    layout().applyTo(world_);
    if (arcana) {
        traffic_.clear();  // sem ruas, sem carros
    } else {
        traffic_.build(city_, data_.cidade, data_.veiculos, seed, estacionados_);  // [veiculos]
        if (debugLineup_) traffic_.clear();  // [montarias] prints da fila sem carros na frente
    }
    trafficFx_.reset();
    inspecting_ = false;
    inspectView_ = camera_.camera();
    const Vec3 c = layout().spawnPoint();
    inspectCam_.reset({c.x, 0.0f, c.z}, 95.0f);
    mobs_.setRealm(mundoId);  // [eldoria] só nascem os mobs deste mundo
    placeBuildings();  // [interiores] antes dos NPCs, que podem morar lá dentro
    initNpcs();  // [npcs]
    placeChest();  // [comercio]
    areaSites_.clear();  // [areas] recolocadas quando os portais do mundo estiverem prontos
    areasProntas_ = false;
    // [mobs] longe do ponto de partida, que é a área segura
    mobs_.setSafePoint(c);
    initMobs();
    initFauna();  // [fauna]
    // [combate] renascimento no ponto de partida da cidade (área segura)
    combat_.takeEvents();
    combat_.clearProjectiles();  // [#124]
    projeteisFx_.reset();
    combat_.setRespawnPoint(c, 0.0f);
    combatFx_.reset();
    habilidadeFx_.reset();  // [habilidades]
    soproFx_.reset();       // [sopro]
    soproPedido_ = false;
    habilidadePedida_ = -1;
    golpePedido_ = false;
    chao_.clear();  // [chao]
    chao_.reseed(world_.seed() ^ 0x43484Fu);
    alvoChao_ = 0;
    coletaveisProntos_ = false;  // [coletaveis] recolocados quando o jogador estiver no mundo
    resetRota();  // [rota] mapa novo, grade nova
}

const Camera3D& Game::activeCamera() const {
    if (!flow_.inGame()) return menuCam_;  // [interface] órbita do menu
    return inspecting_ ? inspectView_ : camera_.camera();
}

void Game::drawCityScene() {
    const Camera3D& cam = activeCamera();
    // [interiores] dentro de um prédio a cidade inteira fica de fora do desenho
    const bool dentro = flow_.inGame() && interiorAtual() != nullptr;
    if (dentro) ClearBackground(BLACK);
    else env_.drawSky(cam);
    BeginMode3D(cam);
    if (!dentro) {
        arcano_.pushLights(env_, cam, elapsed_);  // [arcano] luzes de cristais e portais
        trafficFx_.pushLights(env_, cam, traffic_);  // [farol]
        if (flow_.inGame()) soproFx_.pushLights(env_, elapsed_);  // [sopro]
    }
    interioresFx_.pushLights(env_, cam, elapsed_, dentro ? interior_ : -1);
    env_.beginFrame(cam, elapsed_);
    if (dentro) {
        interioresFx_.drawRoom(interior_, renderer(), env_, alvoPorta_, elapsed_);
        renderer().drawSignsOnly(cam, env_, elapsed_);
    } else {
        renderer().draw(cam, env_, elapsed_);
        interioresFx_.drawDoors(cam, renderer(), env_, alvoPorta_ ? portaAlvo_ : -1, elapsed_);
        arcano_.drawSolid(cam, env_, elapsed_);   // [arcano]
    }
    env_.setEmissive(0.0f);
    if (arena_) fe::drawArenaRoom(*arena_, static_cast<float>(elapsed_));  // [chefe] antes dos hologramas (translúcidos)
    for (const Entity& e : world_.entities()) {
        if (!dentroDoRaio(e) || e.pilotando) continue;  // [npcs] culling por distância; [pilotar] no veículo
        if (e.montaria.ativa()) drawMounted(e);  // [montarias] montaria + cavaleiro na sela
        else characters_.draw(e);
    }
    if (temComercio_) bauFx_.draw(comercio_.bau, static_cast<float>(elapsed_), bauAoAlcance_);  // [comercio]
    drawMountLineup();  // [montarias] WARLOCK_DEBUG_MONTARIAS (prints)
    if (!dentro) trafficFx_.draw(cam, traffic_, cityRenderer_, env_, elapsed_);  // [veiculos]
    drawRiders();  // [pilotar] quem está nos veículos
    if (!dentro) trafficFx_.drawGlass(cam, traffic_, cityRenderer_, env_, elapsed_);  // [motorista] por cima de quem dirige
    drawGroundLoot();  // [chao]
    projeteisFx_.draw(cam, combat_.projectiles());  // [#124] flechas e virotes em voo
    if (flow_.inGame()) habilidadeFx_.draw(world_, data_.habilidades, elapsed_);  // [habilidades]
    if (flow_.inGame() && !dentro) soproFx_.draw(cam);   // [sopro]
    if (!dentro) arcano_.drawGlow(cam, env_, elapsed_);    // [arcano] runas, glifos, portais, partículas
    if (flow_.inGame() && !dentro) drawAreas();          // [areas]
    if (flow_.inGame()) drawArena();          // [chefe]
    if (showColliders_) renderer().drawColliders(cam);
    if (!arena_ && !dentro) env_.drawRain(cam);  // [chefe] não chove lá embaixo
    EndMode3D();
}

// ---------------------------------------------------------------------------
// [npcs] NPCs, interação e diálogo
// ---------------------------------------------------------------------------

void Game::initNpcs() {
    std::vector<std::string> erros;
    npcs_.clear();
    alvoInteracao_ = kInvalidEntity;
    Random rng(world_.seed() ^ 0x4E5043u);
    NpcSpawner::spawnAll(npcDb_, world_, npcs_,
                         [this](const std::string& d, Random& r) { return layout().randomWalkablePoint(d, r); },
                         rng, &erros, realm_.current(),
                         [this](const NpcDef& def, Random& r, Vec3& out) {  // [eldoria] perto de uma estrutura
                             if (def.pertoDe == "ponto_de_partida") {  // [comercio] vendedor ao lado do baú
                                 out = placeShop(layout()).vendedor;
                                 return true;
                             }
                             return layout().pointNearModel(def.distrito, def.pertoDe, def.pertoIndice,
                                                            def.pertoMin, def.pertoMax, r, out);
                         },
                         [this](NpcDef& def, Vec3& out) {  // [interiores] atrás do balcão ou num ponto da sala
                             const int i = interiorIndex(predios_, def.interior);
                             return i >= 0 && interiorSpot(predios_[static_cast<size_t>(i)], def.ponto, out, def.yaw);
                         });
    for (const auto& e : erros) TraceLog(LOG_WARNING, "[npcs] %s", e.c_str());
}

void Game::updateNpcs(float dt) {
    if (conversa_.active()) {
        const int escolha = dialogueUi_.update(conversa_.session(), uiFont_, dt);
        if (escolha >= 0) {
            audio_.play("dialogo_opcao");  // [audio]
            conversa_.choose(static_cast<size_t>(escolha), npcs_);
        }
        if (!conversa_.active()) camera_.setEnabled(true);
        return;
    }
    const Entity* p = world_.player();
    if (IsKeyPressed(KEY_E) && alvoChao_ != 0 && p && p->combate.vivo) {  // [chao] item no chão tem prioridade
        pickUpLoot();
        return;
    }
    if (IsKeyPressed(KEY_R) && alvoChao_ != 0 && p && p->combate.vivo) {  // [#95] pegar tudo
        pickUpAllLoot();
        return;
    }
    if (IsKeyPressed(KEY_E) && alvoInteracao_ != kInvalidEntity && p && p->combate.vivo &&
        conversa_.begin(world_, npcs_, dialogos_, alvoInteracao_, &data_.faccoes, &flags_, &missoes_, &reputacao_)) {
        dialogueUi_.reset();
        camera_.setEnabled(false);  // mouse livre para escolher opções
        return;
    }
    if (IsKeyPressed(KEY_E) && alvoDoma_ != kInvalidEntity && alvoInteracao_ == kInvalidEntity && alvoChao_ == 0 && p &&
        p->combate.vivo) {  // [fauna] oferecer a isca ao bicho
        handleTameKey();
        return;
    }
    // [eldoria] E perto do anel de um portal: atravessa (o NPC e o item no chão têm prioridade)
    if (IsKeyPressed(KEY_E) && alvoPortal_ >= 0 && alvoInteracao_ == kInvalidEntity && alvoChao_ == 0 && p &&
        p->combate.vivo) {
        startTravel();
    }
}

bool Game::dentroDoRaio(const Entity& e) const {
    const Vector3 c = activeCamera().position;
    const float dx = e.pos.x - c.x;
    const float dz = e.pos.z - c.z;
    return dx * dx + dz * dz <= distanciaDesenho_ * distanciaDesenho_;
}

void Game::drawNpcUi() const {
    const Camera3D& cam = camera_.camera();
    npcOverlay_.drawNames(uiFont_, cam, world_, npcs_, alvoInteracao_);
    // [interface] o prompt "[E] Falar com" fica no HUD (Hud::Info::prompt).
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

// Depuração (para prints junto com WARLOCK_DEBUG_SHOT): WARLOCK_DEBUG_NPC=<id>
// põe o jogador diante do NPC e WARLOCK_DEBUG_DIALOGO=1 abre a conversa.
void Game::debugNpcs() {
    static const char* id = std::getenv("WARLOCK_DEBUG_NPC");
    static bool feito = false;
    if (!id || feito || elapsed_ < 0.3f) return;
    feito = true;
    camera_.setEnabled(false);  // mouse parado não mexe no enquadramento do print
    for (NpcState& s : npcs_.npcs()) {
        if (s.def.id != id) continue;
        Entity* n = world_.get(s.entity);
        Entity* p = world_.player();
        if (!n || !p) return;
        setInterior(interiorAt(predios_, n->pos));  // [interiores] atrás do balcão: fala do lado do cliente
        p->pos = n->pos + (interiorAtual() ? directionFromYaw(n->yaw) * 1.9f : Vec3{1.3f, 0.0f, -1.6f});
        p->yaw = yawFromDirection(n->pos - p->pos);
        camera_.reset(*p);
        camera_.setYawPitch(p->yaw + 0.45f, 0.3f);  // de lado: os dois aparecem
        if (std::getenv("WARLOCK_DEBUG_DIALOGO") &&
            conversa_.begin(world_, npcs_, dialogos_, s.entity, &data_.faccoes, &flags_, &missoes_, &reputacao_)) {
            dialogueUi_.reset();
        }
        return;
    }
}
// [npcs] fim

// ---------------------------------------------------------------------------
// [combate] Eventos do CombatSystem e depuração
// ---------------------------------------------------------------------------
void Game::handleCombatEvents() {
    for (const CombatEvent& ev : combat_.takeEvents()) {
        if (const Entity* p = world_.player(); p && ev.tipo == CombatEventType::Acerto && ev.atacante == p->id) {
            const BreathDef* b = MountBreath::defFor(world_, *p);
            if (b && ev.golpe == b->nome) {  // [sopro] alvo em chamas; o nome não se repete a cada acerto
                soproFx_.ignite(ev.alvo);
                CombatEvent semNome = ev;
                semNome.golpe.clear();
                combatFx_.push(semNome, world_);
            } else {
                combatFx_.push(ev, world_);
            }
        } else {
            combatFx_.push(ev, world_);
        }
        audioCombatEvent(ev);       // [audio]
        mobs_.onDeath(world_, ev);  // [mobs] XP e saque
        if (ev.tipo == CombatEventType::Renascer && ev.alvo == world_.playerId()) {
            if (arena_) resetFight(3.0f);  // [chefe] tenta de novo, sem perder o progresso do ato
            if (const Entity* p = world_.player()) {
                camera_.reset(*p);
                camera_.setYawPitch(p->yaw, 0.32f);
            }
        }
        // Brigando, a conversa acaba.
        if (ev.tipo == CombatEventType::Acerto && conversa_.active() &&
            (ev.alvo == world_.playerId() || ev.alvo == conversa_.npc())) {
            conversa_.end(npcs_);
            dialogueUi_.reset();
            camera_.setEnabled(true);
        }
    }
}

// [#95] WARLOCK_DEBUG_LOOT=1 (com WARLOCK_DEBUG_SHOT e WARLOCK_CAM): solta lado a lado, a partir do jogador e ao
// longo do eixo X, um item de cada raridade (comum a lendário) e mostra o aviso de abate com eles.
void Game::debugLoot() {
    static const bool ligado = std::getenv("WARLOCK_DEBUG_LOOT") != nullptr;
    static bool feito = false;
    if (!ligado || feito || elapsed_ < 0.5f) return;
    const Entity* p = world_.player();
    if (!p) return;
    feito = true;
    TraceLog(LOG_INFO, "[#95] loot de teste em %.2f %.2f %.2f", p->pos.x, p->pos.y, p->pos.z);
    const char* itens[] = {"espada_neon", "pistola_neon", "katana_monofilamento", "sobretudo_runico", "lamina_eclipse"};
    std::vector<DropRoll> v;
    for (int i = 0; i < 5; ++i) {
        const Vec3 pos{p->pos.x + 3.0f, p->pos.y, p->pos.z - 3.2f + 1.6f * static_cast<float>(i)};
        chao_.drop(itens[i], 1, pos, 0.0f, 1.0f, world_.playerId(), 15.0f);
        v.push_back({itens[i], 1});
    }
    SaqueSolto s = soltarSaque({}, p->pos, world_.playerId());
    for (const DropRoll& r : v) {
        const ItemDef* d = data_.itens.find(r.item);
        const DropFeedback& fb = data_.drops.regras().feedback[static_cast<size_t>(d->raridade)];
        s.linhas.push_back({"1x " + d->nome, fe::ui::rarityColor(d->raridade), fb.destaque});
    }
    std::reverse(s.linhas.begin(), s.linhas.end());
    combatFx_.pushReward(p->pos, "Goblin Saqueador", 22, s.linhas);
}

// WARLOCK_DEBUG_COMBATE=1 (com WARLOCK_DEBUG_GOLPES, golpes fortes e combos): põe o jogador diante do NPC hostil mais próximo e
// golpeia sozinho (para prints junto com WARLOCK_DEBUG_SHOT).
void Game::debugCombat() {
    // [mobs] WARLOCK_DEBUG_MOB=<id> (ou 1 = qualquer mob) faz o mesmo com um mob.
    static const char* mobAlvo = std::getenv("WARLOCK_DEBUG_MOB");
    static const bool ligado = std::getenv("WARLOCK_DEBUG_COMBATE") != nullptr || mobAlvo;
    static bool posicionado = false;
    if (!ligado || elapsed_ < 0.3f) return;
    Entity* p = world_.player();
    if (!p) return;
    if (!posicionado) {
        posicionado = true;
        camera_.setEnabled(false);
        // [#82] WARLOCK_DEBUG_QUIETO=1 com WARLOCK_DEBUG_MOB=id1,id2,...: enfileira os mobs a 10 m do ponto de
        // chegada, afasta o jogador e fixa uma câmera de frente (print da formação).
        if (std::getenv("WARLOCK_DEBUG_QUIETO") && mobAlvo && std::strchr(mobAlvo, ',')) {
            std::vector<std::string> ids;
            for (std::stringstream ss(mobAlvo); ss.good();) {
                std::string id;
                std::getline(ss, id, ',');
                if (data_.mobs.find(id)) ids.push_back(id);
            }
            // QUIETO=<graus>: direção (yaw absoluto) em que a fila fica em relação ao jogador; a câmera olha de volta.
            const float giro = static_cast<float>(std::atof(std::getenv("WARLOCK_DEBUG_QUIETO"))) * kPi / 180.0f;
            const Vec3 dir = directionFromYaw(giro);
            const Vec3 centro = p->pos + dir * 16.0f;
            const float espaco = 2.6f;
            for (size_t i = 0; i < ids.size(); ++i) {
                const float x = (static_cast<float>(i) - (static_cast<float>(ids.size()) - 1.0f) * 0.5f) * espaco;
                const Vec3 lado{-dir.z, 0.0f, dir.x};
                MobDef parado = *data_.mobs.find(ids[i]);  // formação: ficam no lugar e não atacam
                parado.comportamento = NpcBehavior::Parado;
                parado.agressivo = false;
                const EntityId id = mobs_.spawnMob(world_, npcs_, parado, centro + lado * x);
                if (Entity* m = world_.get(id)) m->yaw = yawFromDirection(dir);  // o modelo olha para -yaw: de frente para a câmera
            }
            p->combate.invulneravel = true;
            const float larg = static_cast<float>(ids.size()) * espaco;
            inspecting_ = true;
            inspectView_.fovy = 50.0f;
            inspectView_.projection = CAMERA_PERSPECTIVE;
            const Vec3 cam = centro - dir * (larg * 1.05f);
            inspectCam_.fix(inspectView_, {cam.x, 2.4f, cam.z}, {centro.x, 1.3f, centro.z});
            p->pos = centro + dir * 70.0f;
            return;
        }
        const Entity* melhor = nullptr;
        float melhorDist = 1e9f;
        for (const Entity& e : world_.entities()) {
            if (e.kind != EntityKind::Npc || !combat_.canHarm(world_, *p, e)) continue;
            if (mobAlvo && (e.mobId.empty() || (std::string(mobAlvo) != "1" && e.mobId != mobAlvo))) continue;
            const float d = distanceXZ(e.pos, p->pos);
            if (d < melhorDist) {
                melhor = &e;
                melhorDist = d;
            }
        }
        // [#82] Mob pedido por id e ainda sem nenhum vivo por perto: nasce 6 m à frente (prints).
        if (!melhor && mobAlvo && std::string(mobAlvo) != "1") {
            if (const MobDef* def = data_.mobs.find(mobAlvo)) {
                const EntityId id = mobs_.spawnMob(world_, npcs_, *def, p->pos + Vec3{0.0f, 0.0f, 6.0f});
                melhor = world_.get(id);
            }
        }
        if (!melhor) {
            TraceLog(LOG_WARNING, "[combate] nenhum NPC hostil para a raça %s", p->racaId.c_str());
            return;
        }
        const bool quieto = std::getenv("WARLOCK_DEBUG_QUIETO") != nullptr;  // [#82] prints: mais longe e de lado
        p->pos = melhor->pos + (quieto ? Vec3{3.6f, 0.0f, -2.2f} : Vec3{1.6f, 0.0f, -1.6f});
        // [#124] WARLOCK_DEBUG_COMBATE_DIST=<m>: luta de longe, num ponto com linha de visão (prints de tiro)
        if (const char* longe = std::getenv("WARLOCK_DEBUG_COMBATE_DIST")) {
            const Vec3 peito{0.0f, 1.0f, 0.0f};
            for (int i = 0; i < 16; ++i) {
                const Vec3 q = melhor->pos + directionFromYaw(kPi * 0.125f * static_cast<float>(i)) * static_cast<float>(std::atof(longe));
                if (world_.raycast(q + peito, melhor->pos + peito) <= 1.0f) continue;
                p->pos = q;
                break;
            }
        }
        p->yaw = yawFromDirection(melhor->pos - p->pos);
        camera_.reset(*p);
        camera_.setYawPitch(p->yaw + (quieto ? 0.45f : 0.5f), quieto ? 0.16f : 0.28f);
        return;
    }
    if (std::getenv("WARLOCK_DEBUG_QUIETO")) return;  // [#82] só posiciona (para ver o mob parado nos prints)
    // [habilidades] WARLOCK_DEBUG_HABILIDADE=N usa a tecla N a cada 2 s.
    static const char* hab = std::getenv("WARLOCK_DEBUG_HABILIDADE");
    if (hab && p->combate.vivo && std::fmod(elapsed_, 2.0f) < GetFrameTime()) habilidadePedida_ = std::atoi(hab) - 1;
    if (!hab && p->combate.vivo && std::fmod(elapsed_, 0.75f) < GetFrameTime()) {
        golpePedido_ = true;
        golpeBuffer_ = 0.3f;
        // [golpes] WARLOCK_DEBUG_GOLPES=chute só chuta; =1 repete murro, murro, chute (giratório).
        static const char* golpes = std::getenv("WARLOCK_DEBUG_GOLPES");
        static int n = 0;
        if (golpes) golpeEntrada_ = (std::string(golpes) == "chute" || n++ % 3 == 2) ? AttackInput::Forte
                                                                                      : AttackInput::Leve;
        camera_.setYawPitch(p->yaw + 0.5f, 0.28f);
    }
}
// [combate] fim

// ---------------------------------------------------------------------------
// [mobs] Mobs do mundo aberto: spawn por área, respawn e recompensas
// ---------------------------------------------------------------------------
void Game::initMobs() {
    mobs_.clear();
    mobs_.reseed(world_.seed() ^ 0x4D4F42u);
    mobs_.populate(world_, npcs_);
    TraceLog(LOG_INFO, "[mobs] %d mobs no mundo", static_cast<int>(mobs_.instances().size()));
    initRifts();  // [fendas] portais deste mundo e timer da primeira fenda
}

void Game::updateMobs(float dt) {
    mobs_.update(world_, npcs_, dt);
    updateFauna(dt);  // [fauna]
    updateGlossaryDiscovery(dt);  // [glossario]
    for (EntityId id : mobs_.takeRemoved()) characters_.forget(id);
    for (const MobReward& r : mobs_.takeRewards()) {
        if (r.matador != world_.playerId()) continue;
        discoverMob(r.mob, r.pos);  // [glossario]
        missoes_.onKill(r.mob);  // [missoes]
        grantXp(r.xp, r.nome);  // [progressao]
        // [chao] o saque cai no chão em volta do corpo; pega com E.
        SaqueSolto saque = soltarSaque(r.itens, r.pos, r.matador);
        if (saque.semEspaco) saque.linhas.push_back({"Mochila cheia: libere espaço para pegar tudo", Color{255, 170, 80, 255}, false});
        combatFx_.pushReward(r.pos, r.nome, r.xp, saque.linhas);
        if (saque.melhor >= 0) audio_.play(data_.drops.regras().feedback[static_cast<size_t>(saque.melhor)].som);  // [audio] por raridade
    }
}
// [mobs] fim

// ---------------------------------------------------------------------------
// [arcano] Camada mágica: runas, glifos, cristais, portais, partículas, auras
// ---------------------------------------------------------------------------
void Game::initArcano() {
    std::string err;
    const bool arcana = emEldoria();  // [eldoria] runas e cristais por região, mais o portal-âncora
    const bool ok = arcana ? arcanoDefs_.loadFromJson(data_.eldoria.arcano, &err)
                           : arcanoDefs_.loadFromFile(data_.dataPath("arcano.json"), &err);
    if (!ok) TraceLog(LOG_WARNING, "[arcano] %s", err.c_str());
    // WARLOCK_ARCANO=0 desliga tudo (para comparar o FPS antes/depois).
    if (const char* a = std::getenv("WARLOCK_ARCANO"); a && std::string(a) == "0") arcanoDefs_.ativo = false;
    env_.setAurora(arcanoDefs_.aurora, arcanoDefs_.ativo);
    if (arcana) arcano_.load(eldoria_.layout, arcanoDefs_, eldoria_.layout.seed, env_, {eldoria_.ancora});
    else arcano_.load(city_, arcanoDefs_, city_.seed, env_);
    portaisPos_.clear();
    for (const Portal& po : arcano_.layout().portais) portaisPos_.push_back(po.pos);
    buildPortalNet();  // [portais] estado e nome de cada portal; tinge os instáveis e apaga os selados
}

void Game::updateArcano(float dt) {
    if (bench_ && elapsed_ > 2.0f) {  // ignora o carregamento inicial
        benchSoma_ += dt;
        benchMax_ = std::max(benchMax_, static_cast<double>(dt));
        ++benchFrames_;
    }
    if (!arcano_.loaded()) return;
    // Auras: NPCs com "aura" no npcs.json ou de raça mágica (arcano.json).
    auraBuf_.clear();
    for (const NpcState& s : npcs_.npcs()) {
        Rgb cor;
        if (!arcanoDefs_.auraFor(s.def.raca, s.def.aura, cor)) continue;
        const Entity* e = world_.get(s.entity);
        if (!e) continue;
        auraBuf_.push_back({fe::toRl(e->pos), Color{cor.r, cor.g, cor.b, 255}, e->altura});
    }
    for (const FaunaInstance& f : fauna_.instances()) {  // [fauna] halo das espécies luminosas
        if (!f.spec || f.spec->brilhoForca <= 0.0f) continue;
        const Entity* e = world_.get(f.entity);
        if (!e || !e->combate.vivo) continue;
        const auto& b = f.spec->brilho;
        auraBuf_.push_back({fe::toRl({e->pos.x, e->pos.y + e->alturaVoo, e->pos.z}), Color{b[0], b[1], b[2], 255}, e->altura});
    }
    if (const Entity* c = world_.get(chefeId_); c && c->combate.vivo) {  // [chefe] destaca o vulto no escuro
        auraBuf_.push_back({fe::toRl(c->pos), Color{220, 80, 255, 255}, c->altura});
    }
    arcano_.setAuras(auraBuf_);
    // Abrir um diálogo conjura um círculo de runas e um surto de partículas.
    if (conversa_.active() && !conversaArcana_) {
        conversaArcana_ = true;
        if (const Entity* n = world_.get(conversa_.npc())) {
            const InteracaoArcanaDefs& i = arcanoDefs_.interacao;
            Rgb cor = i.cor;
            if (const NpcState* s = npcs_.find(conversa_.npc())) arcanoDefs_.auraFor(s->def.raca, s->def.aura, cor);
            arcano_.beginCast(fe::toRl(n->pos), Color{cor.r, cor.g, cor.b, 255}, Color{i.cor2.r, i.cor2.g, i.cor2.b, 255});
        }
    } else if (!conversa_.active() && conversaArcana_) {
        conversaArcana_ = false;
        arcano_.endCast();
    }
    arcano_.update(dt, activeCamera(), elapsed_);
    updateRiftPortals();  // [fendas] o portal da fenda aberta fica instável (cor, tremor e luz)
}

// WARLOCK_DEBUG_BENCH: grava <print>.txt com o tempo médio de frame.
void Game::writeBench() const {
    if (benchFrames_ <= 0 || debugShot_.empty()) return;
    const double ms = benchSoma_ / benchFrames_ * 1000.0;
    if (FILE* f = std::fopen((debugShot_ + ".txt").c_str(), "w")) {
        std::fprintf(f, "arcano=%s frames=%d media_ms=%.3f fps=%.1f pior_frame_ms=%.2f\n",
                     arcanoDefs_.ativo ? "on" : "off", benchFrames_, ms, 1000.0 / ms, benchMax_ * 1000.0);
        std::fclose(f);
    }
}
// [arcano] fim

} // namespace warlock
