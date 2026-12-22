// [eldoria] Mundos do jogo e travessia dos portais (issue #78): a cidade (Nexo) e
// Eldoria, ligados pelos portais do arcano.json. Dados em assets/data/mundos.json.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Game.hpp"
#include "Convert.hpp"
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
    portalNet_.clear();  // [portais]
    portalMenu_ = false;
    chegadaPendente_ = {};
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
    if (!portalNet_.hasRealm(realm_.current()) && arcano_.loaded()) buildPortalNet();  // [portais] rede zerada (novo jogo/save)
    const bool menuUsou = updatePortalMenuFrame();
    switch (realm_.update(dt)) {
    case TravelStep::Trocar:
        if (realm_.destination() == realm_.current()) teleportToPending();  // [portais] viagem rápida no mesmo mundo
        else switchRealm(realm_.destination());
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
    if (p && p->combate.vivo && !conversa_.active() && !realm_.traveling() && !portalMenu_ && !menuUsou) {
        alvoPortal_ = nearestPortal(portaisPos_, p->pos, data_.mundos.rules().raioPortal);
    }
    if (!realm_.traveling()) discoverNearbyPortals();  // [portais]
    updatePortalSound(dt);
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
    // WARLOCK_DEBUG_MENU_PORTAL=1: descobre os portais do mundo, vai ao primeiro e abre o menu de destinos.
    static const char* menu = std::getenv("WARLOCK_DEBUG_MENU_PORTAL");
    static bool menuFeito = false;
    if (menu && !menuFeito && elapsed_ > 1.0f && world_.player() && !portaisPos_.empty() && !realm_.traveling()) {
        menuFeito = true;
        for (const PortalInfo& info : portalNet_.realm(realm_.current())) realm_.discover(info.mundo, info.indice);
        realm_.discover("eldoria", 0);
        buildPortalNet();
        Entity* p = world_.player();
        p->pos = Vec3{portaisPos_[0].x, p->pos.y, portaisPos_[0].z + 2.5f};
        p->stats.energia = std::min(p->stats.energia, 30.0f);
        alvoPortal_ = nearestPortal(portaisPos_, p->pos, data_.mundos.rules().raioPortal);
        startTravel();
    }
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

// E perto de um portal: abre o menu de viagem rápida (se há destinos descobertos)
// ou atravessa direto para o mundo ligado a este.
void Game::startTravel() {
    if (realm_.traveling() || portalMenu_) return;
    const PortalInfo* info = portalNet_.find(realm_.current(), alvoPortal_);
    const PortalDefs& pd = data_.portais;
    Entity* p = world_.player();
    if (info && !canCross(pd, *info)) {  // selado
        audio_.play(pd.sounds().negado);
        if (p) combatFx_.pushNotice(p->pos, pd.texts().selado, {});
        return;
    }
    if (info && p && pd.state(info->estado).teleporte) {
        const auto opcoes = fastTravelOptions(pd, portalNet_, realm_, info->id, p->stats.energia);
        if (!opcoes.empty()) {
            openPortalMenu(*info, opcoes);
            return;
        }
    }
    crossPortal(info);
}

// Atravessa para o mundo ligado ao portal (grátis se estável; o instável gasta energia).
void Game::crossPortal(const PortalInfo* info) {
    const RealmDef* atual = data_.mundos.find(realm_.current());
    if (!atual || alvoPortal_ < 0 || alvoPortal_ >= static_cast<int>(arcano_.layout().portais.size())) return;
    const PortalDefs& pd = data_.portais;
    Entity* jogador = world_.player();
    if (info && jogador) {
        const float custo = crossCost(pd, *info);
        if (custo > jogador->stats.energia) {
            audio_.play(pd.sounds().negado);
            combatFx_.pushNotice(jogador->pos, pd.texts().semEnergia, {});
            return;
        }
    }
    const RealmRules& regras = data_.mundos.rules();
    const RealmDef* destino = data_.mundos.find(atual->destino);
    if (!destino || !realm_.begin(destino->id, regras)) return;
    if (info && jogador) jogador->stats.energia -= crossCost(pd, *info);
    audio_.play(pd.sounds().atravessar);
    const Portal& po = arcano_.layout().portais[static_cast<size_t>(alvoPortal_)];
    leaveVehicleForTravel();
    if (Entity* p = world_.player(); p && p->montaria.ativa() && !regras.montariasAtravessam) dismount(world_, *p);
    chegadaPendente_ = {};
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
        if (const Entity* p = world_.player()) combatFx_.pushNotice(p->pos, pd.texts().descoberta, {});
    }
    const auto& frases = destino->carregando;
    fraseCarregando_ = frases.empty() ? data_.mundos.texts().carregando
                                      : frases[(static_cast<size_t>(alvoPortal_) * 7 +
                                                static_cast<size_t>(elapsed_ * 1000.0f)) % frases.size()];
    alvoPortal_ = -1;
}

// Veículos não atravessam: o jogador desce e segue a pé.
void Game::leaveVehicleForTravel() {
    if (!conduzindo_.active()) return;
    exitVehicle();
    if (const Entity* p = world_.player()) combatFx_.pushNotice(p->pos, data_.mundos.texts().veiculoFica, {});
}

// ---------------------------------------------------------------------------
// [portais] Rede de portais, descoberta e viagem rápida (#46)
// ---------------------------------------------------------------------------
namespace {
std::vector<std::string> districtNames(const CityLayout& c) {
    std::vector<std::string> n;
    for (const District& d : c.distritos) n.push_back(d.nome);
    return n;
}
} // namespace

// Portais do mundo atual (os do arcano carregado) e, se já foram descobertos
// portais de outro mundo, os desse mundo também (para a lista de destinos).
void Game::buildPortalNet() {
    const PortalDefs& pd = data_.portais;
    const std::string atual = realm_.current();
    portalNet_.setRealm(atual, buildPortalInfos(pd, atual, layout().seed, arcano_.layout().portais, districtNames(layout())));
    auto& visuais = arcano_.layoutMutavel().portais;
    for (size_t i = 0; i < visuais.size(); ++i) {
        if (const PortalInfo* info = portalNet_.find(atual, static_cast<int>(i))) applyPortalLook(pd, *info, visuais[i]);
    }
    for (const PortalInfo& i : portalNet_.realm(atual)) {
        TraceLog(LOG_INFO, "[portais] %s '%s' (%s) em (%.0f, %.0f)", i.id.c_str(), i.nome.c_str(),
                 portalStateId(i.estado), i.pos.x, i.pos.z);
    }
    for (const RealmDef& m : data_.mundos.all()) {
        if (m.id == atual || portalNet_.hasRealm(m.id)) continue;
        const std::string prefixo = m.id + ":";
        const bool conhecido = std::any_of(realm_.discoveredPortals().begin(), realm_.discoveredPortals().end(),
                                           [&](const std::string& k) { return k.compare(0, prefixo.size(), prefixo) == 0; });
        if (!conhecido) continue;
        std::vector<Portal> portais;
        std::vector<std::string> nomes;
        uint64_t seed = 0;
        if (m.gerador == "eldoria") {
            seed = m.seed ? m.seed : data_.eldoria.seed;
            const EldoriaWorld mundo = generateEldoria(seed, data_.eldoria);
            portais.push_back(mundo.ancora);
            nomes = districtNames(mundo.layout);
        } else {
            const CityLayout cidade = generateCity(seedCidade_, data_.cidade);
            seed = cidade.seed;
            ArcanoDefs defs;
            if (defs.loadFromFile(data_.dataPath("arcano.json")) && defs.ativo) portais = generateArcano(cidade, defs, cidade.seed).portais;
            nomes = districtNames(cidade);
        }
        portalNet_.setRealm(m.id, buildPortalInfos(pd, m.id, seed, portais, nomes));
    }
}

// Chegar perto de um portal o descobre (vale para a viagem rápida).
void Game::discoverNearbyPortals() {
    const Entity* p = world_.player();
    if (!p || !p->combate.vivo) return;
    const PortalDefs& pd = data_.portais;
    for (const PortalInfo& info : portalNet_.realm(realm_.current())) {
        if (realm_.discovered(info.mundo, info.indice)) continue;
        if (distanceXZ(p->pos, info.pos) > pd.rules().raioDescoberta) continue;
        realm_.discover(info.mundo, info.indice);
        combatFx_.pushNotice(p->pos, pd.texts().descoberta, {info.nome});
        audio_.play(pd.sounds().descoberta);
    }
}

// Zumbido elétrico dos portais instáveis por perto.
void Game::updatePortalSound(float dt) {
    somInstavel_ -= dt;
    if (somInstavel_ > 0.0f || realm_.traveling()) return;
    somInstavel_ = 2.3f;
    const Entity* p = world_.player();
    if (!p) return;
    const PortalDefs& pd = data_.portais;
    for (const PortalInfo& info : portalNet_.realm(realm_.current())) {
        if (info.estado != PortalState::Instavel) continue;
        if (distanceXZ(p->pos, info.pos) > pd.rules().raioSom) continue;
        audio_.playAt(pd.sounds().instavel, fe::toRl(info.pos), 0.5f);
        return;
    }
}

void Game::openPortalMenu(const PortalInfo& origem, const std::vector<TravelOption>& opcoes) {
    const PortalDefs& pd = data_.portais;
    const RealmDef* atual = data_.mundos.find(realm_.current());
    const RealmDef* ligado = atual ? data_.mundos.find(atual->destino) : nullptr;
    portalItens_.clear();
    auto formata = [](const std::string& modelo, const std::string& valor) {
        std::string r = modelo;
        const size_t i = r.find("%s");
        if (i != std::string::npos) r.replace(i, 2, valor);
        return r;
    };
    PortalMenuItem natural;
    natural.rotulo = formata(pd.texts().menuAtravessar, ligado ? ligado->nome : std::string("?"));
    const float custoNatural = crossCost(pd, origem);
    const Entity* p = world_.player();
    if (custoNatural > 0.0f) {
        natural.detalhe = std::to_string(static_cast<int>(custoNatural)) + " EN";
        natural.ativo = p && p->stats.energia >= custoNatural;
    }
    portalItens_.push_back(natural);
    for (const TravelOption& o : opcoes) {
        PortalMenuItem it;
        it.destinoId = o.destino->id;
        it.rotulo = o.destino->nome;
        if (o.destino->mundo != realm_.current()) {
            const RealmDef* m = data_.mundos.find(o.destino->mundo);
            if (m) it.rotulo += " (" + m->nome + ")";
        }
        it.detalhe = o.estado == TravelCheck::Ok ? std::to_string(static_cast<int>(o.custo)) + " EN"
                                                 : std::string(travelCheckText(pd.texts(), o.estado));
        it.ativo = o.estado == TravelCheck::Ok;
        portalItens_.push_back(it);
    }
    portalOrigem_ = origem.id;
    portalSel_ = 0;
    portalMenu_ = true;
    audio_.play(pd.sounds().menu);
}

// Teclas do menu. Devolve true no quadro em que algo foi confirmado (o E não
// deve valer também como interação).
bool Game::updatePortalMenuFrame() {
    if (!portalMenu_) return false;
    const Entity* p = world_.player();
    const PortalInfo* origem = portalNet_.find(portalOrigem_);
    if (!p || !origem || !p->combate.vivo || conversa_.active() || realm_.traveling() ||
        distanceXZ(p->pos, origem->pos) > data_.mundos.rules().raioPortal + 2.0f) {
        portalMenu_ = false;
        return false;
    }
    const int n = static_cast<int>(portalItens_.size());
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
        portalSel_ = (portalSel_ + n - 1) % n;
        audio_.play("dialogo_opcao");
    }
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
        portalSel_ = (portalSel_ + 1) % n;
        audio_.play("dialogo_opcao");
    }
    if (!(IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ENTER))) return false;
    const PortalMenuItem item = portalItens_[static_cast<size_t>(portalSel_)];
    if (!item.ativo) {
        audio_.play(data_.portais.sounds().negado);
        if (!item.detalhe.empty()) combatFx_.pushNotice(p->pos, item.detalhe, {});
        return true;
    }
    portalMenu_ = false;
    const std::string origemId = portalOrigem_;
    if (item.destinoId.empty()) {
        alvoPortal_ = origem->indice;
        crossPortal(origem);
    } else {
        startFastTravel(origemId, item.destinoId);
    }
    return true;
}

// Viagem rápida: gasta energia, faz a transição e surge em frente ao portal de destino.
void Game::startFastTravel(const std::string& origemId, const std::string& destinoId) {
    const PortalDefs& pd = data_.portais;
    Entity* p = world_.player();
    const PortalInfo* o = portalNet_.find(origemId);
    const PortalInfo* d = portalNet_.find(destinoId);
    if (!p || !o || !d) return;
    const TravelCheck c = checkFastTravel(pd, portalNet_, realm_, origemId, destinoId, p->stats.energia);
    if (c != TravelCheck::Ok) {
        audio_.play(pd.sounds().negado);
        combatFx_.pushNotice(p->pos, travelCheckText(pd.texts(), c), {});
        return;
    }
    const RealmRules& regras = data_.mundos.rules();
    const bool mesmo = d->mundo == realm_.current();
    if (!realm_.begin(d->mundo, regras, mesmo)) return;
    const float custo = travelCost(pd, *o, *d);
    p->stats.energia -= custo;
    audio_.play(pd.sounds().atravessar);
    leaveVehicleForTravel();
    if (Entity* m = world_.player(); m && m->montaria.ativa() && !mesmo && !regras.montariasAtravessam) dismount(world_, *m);
    // Em Eldoria a chegada é a do mundo (clareira da âncora); nos portais da cidade surge em frente ao anel.
    chegadaPendente_ = {};
    if (d->mundo == "nexo" || data_.mundos.find(d->mundo)->gerador == "cidade") {
        chegadaPendente_.valido = true;
        chegadaPendente_.mundo = d->mundo;
        chegadaPendente_.portal = d->indice;
        chegadaPendente_.pos = arrivalPoint(d->pos, d->yaw, regras.distanciaChegada);
        chegadaPendente_.yaw = arrivalYaw(d->yaw);
    }
    if (!mesmo && o->mundo != d->mundo && data_.mundos.find(o->mundo)->gerador == "cidade") {  // o retorno vale para o portal de saída
        ReturnPoint r;
        r.valido = true;
        r.mundo = o->mundo;
        r.portal = o->indice;
        r.pos = arrivalPoint(o->pos, o->yaw, regras.distanciaChegada);
        r.yaw = arrivalYaw(o->yaw);
        realm_.setReturnPoint(r);
    }
    char gasto[64];
    std::snprintf(gasto, sizeof gasto, pd.texts().gasto.c_str(), static_cast<int>(custo));
    combatFx_.pushNotice(p->pos, gasto, {d->nome});
    const RealmDef* destinoMundo = data_.mundos.find(d->mundo);
    const auto frases = destinoMundo ? destinoMundo->carregando : std::vector<std::string>{};
    fraseCarregando_ = frases.empty() ? data_.mundos.texts().carregando
                                      : frases[static_cast<size_t>(elapsed_ * 1000.0f) % frases.size()];
    alvoPortal_ = -1;
}

// Fim da saída de uma viagem rápida dentro do mesmo mundo: teleporta o jogador.
void Game::teleportToPending() {
    Entity* p = world_.player();
    if (!p || !chegadaPendente_.valido) return;
    p->pos = chegadaPendente_.pos;
    p->yaw = chegadaPendente_.yaw;
    p->vel = Vec3{};
    camera_.setYawPitch(chegadaPendente_.yaw, camera_.pitch());
    chegadaPendente_ = {};
}

// Painel de destinos no centro da tela.
void Game::drawPortalMenu() const {
    if (!portalMenu_ || portalItens_.empty()) return;
    const float s = ui::uiScale();
    const float w = 560.0f * s;
    const float linha = 40.0f * s;
    const float h = 110.0f * s + linha * static_cast<float>(portalItens_.size());
    const Rectangle r{ui::screenW() * 0.5f - w * 0.5f, ui::screenH() * 0.5f - h * 0.5f, w, h};
    ui::drawPanel(r, Color{155, 107, 255, 255}, 0.95f);
    ui::textCentered(fonts_.titulo, data_.portais.texts().menuTitulo, r.x + w * 0.5f, r.y + 14.0f * s, 34.0f * s,
                     Color{255, 210, 122, 255});
    float y = r.y + 70.0f * s;
    for (size_t i = 0; i < portalItens_.size(); ++i) {
        const PortalMenuItem& it = portalItens_[i];
        const bool sel = static_cast<int>(i) == portalSel_;
        if (sel) DrawRectangle(static_cast<int>(r.x + 14.0f * s), static_cast<int>(y - 4.0f * s), static_cast<int>(w - 28.0f * s),
                               static_cast<int>(linha - 4.0f * s), ui::withAlpha(Color{155, 107, 255, 255}, 0.3f));
        Color cor = it.ativo ? Color{235, 235, 255, 255} : Color{140, 140, 165, 255};
        ui::text(fonts_.texto, (sel ? "> " : "  ") + it.rotulo, Vector2{r.x + 28.0f * s, y}, 24.0f * s, cor);
        if (!it.detalhe.empty()) {
            const float tw = MeasureTextEx(fonts_.texto, it.detalhe.c_str(), 22.0f * s, 0.0f).x;
            ui::text(fonts_.texto, it.detalhe, Vector2{r.x + w - 28.0f * s - tw, y + 2.0f * s}, 22.0f * s,
                     it.ativo ? Color{255, 210, 122, 255} : Color{255, 120, 140, 255});
        }
        y += linha;
    }
    ui::textCentered(fonts_.texto, data_.portais.texts().menuDica, r.x + w * 0.5f, r.y + h - 34.0f * s, 18.0f * s,
                     Color{170, 170, 200, 255});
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
    if (chegadaPendente_.valido && chegadaPendente_.mundo == destino->id) {  // [portais] viagem rápida a um portal
        pos = chegadaPendente_.pos;
        yaw = chegadaPendente_.yaw;
    }
    chegadaPendente_ = {};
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
