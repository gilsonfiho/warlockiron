// [eldoria] Mundos do jogo e travessia dos portais (issue #78): a cidade (Nexo) e
// Eldoria, ligados pelos portais do arcano.json. Dados em assets/data/mundos.json.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "Game.hpp"
#include "city/CityGenerator.hpp"

namespace warlock {
namespace ui = fe::ui;

bool Game::emEldoria() const {
    const RealmDef* d = data_.mundos.find(realm_.current());
    return d && d->gerador == "eldoria";
}

const CityLayout& Game::layout() const { return emEldoria() ? eldoria_.layout : city_; }

fe::CityRenderer& Game::renderer() { return emEldoria() ? eldoriaRenderer_ : cityRenderer_; }

void Game::resetRealms() {
    realm_.reset(data_.mundos.initial());
    alvoPortal_ = -1;
    avisoChegada_ = 0.0f;
    rift_.setFechadas(0);  // [fendas] novo jogo
}

// Gera (uma vez) e carrega o cenário do mundo atual; trocar de mundo só religa
// ambiente, luzes, minimapa e a camada arcana.
void Game::loadRealmScenery() {
    bool novo = false;
    if (emEldoria()) {
        if (!eldoriaBuilt_) {
            const RealmDef* def = data_.mundos.find(realm_.current());
            eldoria_ = generateEldoria(def && def->seed ? def->seed : data_.eldoria.seed, data_.eldoria);
            eldoriaRenderer_.unload();
            eldoriaRenderer_.load(assetsDir_, eldoria_.layout, data_.eldoria.cidade, env_);
            eldoriaBuilt_ = true;
            novo = true;
        }
    } else {
        const uint64_t seed = world_.seed();
        if (!cityBuilt_ || city_.seed != seed) {
            city_ = generateCity(seed, data_.cidade);
            estacionados_ = TrafficSystem::takeParked(city_, data_.veiculos);  // [pilotar] viram veículos
            cityRenderer_.unload();
            cityRenderer_.load(assetsDir_, city_, data_.cidade, env_);
            cityBuilt_ = true;
            novo = true;
        }
    }
    if (!novo && cenaMundo_ == realm_.current()) return;
    cenaMundo_ = realm_.current();
    env_.setStaticLights(&layout().luzes);
    env_.setAmbience(emEldoria() ? data_.eldoria.cidade.mundo.ambiente : data_.cidade.mundo.ambiente);
    rebuildMinimap();  // [interface]
    initArcano();      // [arcano] runas, cristais e portais do mundo atual
}

// Por frame: avança a travessia e acha o portal ao alcance do E.
void Game::updateRealms(float dt) {
    if (avisoChegada_ > 0.0f) avisoChegada_ -= dt;
    switch (realm_.update(dt)) {
    case TravelStep::Trocar:
        switchRealm(realm_.destination());
        break;
    case TravelStep::Terminou:
        if (const RealmDef* def = data_.mundos.find(realm_.current())) {
            if (const Entity* p = world_.player()) {
                combatFx_.pushNotice(p->pos, def->chegada.titulo, {def->chegada.texto});
            }
            avisoChegada_ = 4.0f;
        }
        if (debugShot_.empty()) saveGame(nullptr);  // chegar a um mundo novo é um bom checkpoint
        break;
    case TravelStep::Nada:
        break;
    }
    debugRealms();
    alvoPortal_ = -1;
    const Entity* p = world_.player();
    if (p && p->combate.vivo && !conversa_.active() && !realm_.traveling()) {
        alvoPortal_ = nearestPortal(portaisPos_, p->pos, data_.mundos.rules().raioPortal);
    }
}

// Depuração (prints, com WARLOCK_DEBUG_SHOT): WARLOCK_DEBUG_MUNDO=<id> vai direto para o mundo;
// WARLOCK_DEBUG_PORTAL=N leva o jogador ao portal mais próximo e atravessa N vezes (ida, volta...),
// uma a cada 5 s, para mostrar a transição.
void Game::debugRealms() {
    static const char* mundo = std::getenv("WARLOCK_DEBUG_MUNDO");
    static const char* portal = std::getenv("WARLOCK_DEBUG_PORTAL");
    static bool irFeito = false;
    static int restantes = portal ? std::max(1, std::atoi(portal)) : 0;
    static float proxima = 0.15f;
    if (elapsed_ < proxima || !world_.player() || realm_.traveling()) return;
    if (mundo && !irFeito) {
        irFeito = true;
        if (data_.mundos.find(mundo)) switchRealm(mundo);
        proxima = elapsed_ + 5.0f;
        return;
    }
    if (restantes <= 0 || portaisPos_.empty()) return;
    --restantes;
    proxima = elapsed_ + 5.0f;
    Entity* p = world_.player();
    const Vec3 alvo = portaisPos_.back();
    p->pos = Vec3{alvo.x, p->pos.y, alvo.z + 2.0f};
    alvoPortal_ = nearestPortal(portaisPos_, p->pos, data_.mundos.rules().raioPortal);
    startTravel();
}

// E perto de um portal: começa a atravessar para o mundo ligado a este.
void Game::startTravel() {
    const RealmDef* atual = data_.mundos.find(realm_.current());
    if (!atual || alvoPortal_ < 0 || alvoPortal_ >= static_cast<int>(arcano_.layout().portais.size())) return;
    const RealmRules& regras = data_.mundos.rules();
    const RealmDef* destino = data_.mundos.find(atual->destino);
    if (!destino || !realm_.begin(destino->id, regras)) return;
    const Portal& po = arcano_.layout().portais[static_cast<size_t>(alvoPortal_)];
    if (conduzindo_.active()) {  // veículos não atravessam: o jogador desce e segue a pé
        exitVehicle();
        if (const Entity* p = world_.player()) combatFx_.pushNotice(p->pos, data_.mundos.texts().veiculoFica, {});
    }
    if (Entity* p = world_.player(); p && p->montaria.ativa() && !regras.montariasAtravessam) dismount(world_, *p);
    if (!emEldoria()) {  // guarda o portal da cidade: o retorno surge em frente a ele
        ReturnPoint r;
        r.valido = true;
        r.mundo = atual->id;
        r.portal = alvoPortal_;
        r.pos = arrivalPoint(po.pos, po.yaw, regras.distanciaChegada);
        r.yaw = arrivalYaw(po.yaw);
        realm_.setReturnPoint(r);
    }
    if (realm_.discover(atual->id, alvoPortal_)) {
        if (const Entity* p = world_.player()) combatFx_.pushNotice(p->pos, data_.mundos.texts().descoberta, {});
    }
    const auto& frases = destino->carregando;
    fraseCarregando_ = frases.empty() ? data_.mundos.texts().carregando
                                      : frases[(static_cast<size_t>(alvoPortal_) * 7 +
                                                static_cast<size_t>(elapsed_ * 1000.0f)) % frases.size()];
    alvoPortal_ = -1;
}

// Troca o mundo mantendo o jogador (nível, inventário, habilidades e montaria).
void Game::switchRealm(const std::string& destinoId) {
    const RealmDef* destino = data_.mundos.find(destinoId);
    const Entity* atual = world_.player();
    if (!destino || !atual) return;
    resetDriving();
    Entity jogador = *world_.player();
    realm_.setCurrent(destino->id);
    realm_.markVisited(destino->id);
    buildWorld(data_.cidade.mundo.seed);  // apaga o mundo antigo e gera/carrega o novo

    Vec3 pos = layout().spawnPoint();
    float yaw = emEldoria() ? layout().yawChegada : 0.0f;
    if (!emEldoria() && realm_.returnPoint().valido && realm_.returnPoint().mundo == destino->id) {
        pos = realm_.returnPoint().pos;
        yaw = realm_.returnPoint().yaw;
    }
    jogador.pos = pos;
    jogador.yaw = yaw;
    jogador.vel = Vec3{};
    jogador.pilotando = false;
    world_.setPlayerId(world_.spawn(std::move(jogador)));
    setupPlayerCamera();
    TraceLog(LOG_INFO, "[mundos] %s: chegada em (%.1f, %.1f)", destino->id.c_str(), pos.x, pos.z);
}

// Clarão do vórtice, tela de carregamento e clarão de chegada (por cima de tudo).
void Game::drawTravelOverlay() const {
    const float a = realm_.overlay();
    if (a <= 0.0f) return;
    const int w = GetScreenWidth();
    const int h = GetScreenHeight();
    const float t = static_cast<float>(elapsed_);
    const bool carregando = realm_.phase() == TravelPhase::Carregando;
    const Color base = carregando ? Color{9, 8, 20, 255} : Color{196, 160, 255, 255};
    DrawRectangle(0, 0, w, h, ui::withAlpha(base, std::min(1.0f, a * (carregando ? 1.0f : 0.92f))));
    // Anéis girando para dentro: lembra o vórtice do portal.
    const Vector2 c{w * 0.5f, h * 0.5f};
    const float menor = static_cast<float>(std::min(w, h));
    for (int i = 0; i < 7; ++i) {
        const float f = std::fmod(t * 0.55f + static_cast<float>(i) / 7.0f, 1.0f);
        const float r = menor * (0.05f + 0.75f * (1.0f - f));
        const Color cor = i % 2 ? Color{255, 210, 122, 255} : Color{155, 107, 255, 255};
        DrawRing(c, r, r + 3.0f * ui::uiScale(), 0.0f, 360.0f, 64, ui::withAlpha(cor, a * f * 0.9f));
    }
    if (!carregando) return;
    const RealmDef* dest = data_.mundos.find(realm_.destination());
    const float s = ui::uiScale();
    ui::textCentered(fonts_.titulo, dest ? dest->nome : std::string(), c.x, c.y - 70.0f * s, 64.0f * s,
                     Color{255, 210, 122, 255});
    if (dest && !dest->subtitulo.empty()) {
        ui::textCentered(fonts_.texto, dest->subtitulo, c.x, c.y + 4.0f * s, 24.0f * s, Color{200, 190, 240, 255});
    }
    ui::textCentered(fonts_.texto, fraseCarregando_, c.x, c.y + 80.0f * s, 22.0f * s, Color{170, 170, 200, 255});
    ui::textCentered(fonts_.texto, data_.mundos.texts().carregando, c.x, h - 70.0f * s, 20.0f * s,
                     ui::withAlpha(Color{200, 200, 230, 255}, 0.6f + 0.4f * std::sin(t * 4.0f)));
}

} // namespace warlock
