// [interface] Telas (menu, criação, pausa, opções), HUD, opções e save.
// Fica num arquivo próprio para o Game.cpp continuar pequeno.
#include "Game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <string>

#include "Convert.hpp"
#include "core/Version.hpp"
#include "player/PlayerName.hpp"
#include "rlgl.h"
#include "save/SaveGame.hpp"
#include "save/SavePaths.hpp"

namespace warlock {
namespace ui = fe::ui;

namespace {
Color rgb(const Rgb& c, unsigned char a = 255) { return Color{c.r, c.g, c.b, a}; }

Color districtColor(const District& d) {
    return d.neon.empty() ? ui::cor::Ciano : rgb(d.neon.front());
}

std::string horaAgora() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%H:%M", &tm);
    return buf;
}

// "2026-12-09T14:32:10" -> "09/12 14:32"
std::string dataCurta(const std::string& iso) {
    if (iso.size() < 16) return iso;
    return iso.substr(8, 2) + "/" + iso.substr(5, 2) + " " + iso.substr(11, 5);
}
} // namespace

// --- Ciclo de vida -------------------------------------------------------------
void Game::initInterface() {
    // Save e opções: %APPDATA%/WarlockIron (Windows) ou ~/.local/share/warlockiron,
    // com <exe>/saves como reserva. WARLOCK_SAVE_DIR força outra pasta (testes, prints).
    const std::string reserva = std::string(GetApplicationDirectory()) + "saves";
    if (const char* dir = std::getenv("WARLOCK_SAVE_DIR")) dataDir_ = resolveDataDir(dir, reserva);
    else dataDir_ = resolveDataDir(userDataDir(), reserva);
    savePath_ = savePathIn(dataDir_);
    configPath_ = configPathIn(dataDir_);
    TraceLog(LOG_INFO, "Save e opções em: %s", dataDir_.c_str());

    loadSettings(configPath_, settings_);
    applySettings();
    fonts_.load(assetsDir_);
    sons_.load();
    creation_.load();
    blur_.load();

    // O menu já mostra a cidade (mesmo seed de um jogo novo).
    resetRealms();  // [eldoria]
    buildWorld(data_.cidade.mundo.seed);
    menuOrbit_ = 0.6f;
    updateMenuCamera(0.0f);

    if (const char* tela = std::getenv("WARLOCK_DEBUG_SCREEN")) debugScreen_ = tela;
    if (!debugRace_.empty()) ultimaRaca_ = debugRace_;
    const bool depuracaoDeJogo = std::getenv("WARLOCK_DEBUG_NPC") || std::getenv("WARLOCK_DEBUG_WALK") ||
                                 std::getenv("WARLOCK_CAM") || std::getenv("WARLOCK_DEBUG_RACE") ||
                                 std::getenv("WARLOCK_DEBUG_INTERIOR");
    if (debugScreen_.empty() && depuracaoDeJogo) debugScreen_ = "jogo";

    enterMainMenu();
    if (debugScreen_ == "criacao") {
        flow_.handle(FlowEvent::NovoJogo);
        enterCreation();
        if (!debugClasse_.empty()) {  // [classes] abre direto no passo da classe
            creation_.enter(data_, characters_, kNomePadrao, ultimaRaca_, debugClasse_,
                            ui::CharacterCreation::Modo::Novo);
            creation_.avancar(data_);
        }
    } else if (debugScreen_ == "jogo" || debugScreen_ == "pausa" || debugScreen_ == "inventario" ||
               debugScreen_ == "glossario" || debugScreen_ == "diario" || debugScreen_ == "bau" || debugScreen_ == "loja" || debugScreen_ == "forja" ||
               debugScreen_ == "mapa") {
        startNewGame(kNomePadrao, debugRace_.empty() ? "humano" : debugRace_, debugClasse_);
    } else if (debugScreen_ == "continuar") {  // abre o save existente (testa o Continuar)
        continuarOuEscolherClasse();
    } else if (debugScreen_ == "opcoes") {
        flow_.handle(FlowEvent::AbrirOpcoes);
        options_.enter(settings_);
    }
    flowChanges_ = flow_.changes();
    ultimaBase_ = flow_.base();
    fade_ = 1.0f;
}

void Game::shutdownInterface() {
    creation_.unload();
    blur_.unload();
    sons_.unload();
    fonts_.unload();
}

void Game::applySettings() {
    settings_.clamp();
    if (IsAudioDeviceReady()) SetMasterVolume(settings_.volume);
    applyAudioVolumes();  // [audio] música, ambiente e efeitos
    camera_.settings().sensibilidadeMouse = 0.0025f * settings_.sensibilidade;
    const bool cheia = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    if (cheia != settings_.telaCheia) {
        ToggleBorderlessWindowed();
        blur_.invalidate();
    }
}

void Game::storeSettings() {
    std::string err;
    if (!saveSettings(configPath_, settings_, &err)) TraceLog(LOG_WARNING, "opções: %s", err.c_str());
}

// --- Navegação ---------------------------------------------------------------------
std::set<std::string> Game::finaisVistos() const {
    std::set<std::string> vistos;
    for (const std::string& path : listarSaves(dataDir_)) {
        if (const auto s = readSave(path)) {
            const std::set<std::string> doSave = endingsInSave(s->extra);
            vistos.insert(doSave.begin(), doSave.end());
        }
    }
    return vistos;
}

void Game::enterMainMenu() {
    std::vector<ui::PersonagemSalvo> personagens;
    bool corrompido = false;
    saves_.clear();
    for (const std::string& path : listarSaves(dataDir_)) {
        auto s = readSave(path);
        if (!s) {
            corrompido = true;  // o arquivo fica na pasta, o jogo novo não grava por cima
            continue;
        }
        normalizeSave(*s, data_);
        const RaceDef* r = data_.racas.find(s->racaId);
        const District* d = data_.cidade.findDistrict(s->distritoAtual);
        if (!d) d = data_.eldoria.cidade.findDistrict(s->distritoAtual);  // [eldoria] save feito no outro mundo
        std::string detalhe = d ? d->nome + "  ·  " : std::string();
        detalhe += "Nível " + std::to_string(s->progresso.nivel);
        if (!s->dataHora.empty()) detalhe += "  ·  " + dataCurta(s->dataHora);
        personagens.push_back({s->nomeJogador + "  ·  " + (r ? r->nome : s->racaId), detalhe});
        saves_.push_back(path);
    }
    savePath_ = saves_.empty() ? savePathIn(dataDir_) : saves_.front();
    mainMenu_.enter(std::move(personagens), corrompido, endingList(finaisVistos()), data_.finais.texts());
    camera_.setCursorLocked(false);
}

void Game::enterCreation() {
    creation_.enter(data_, characters_, kNomePadrao, ultimaRaca_);
}

void Game::startNewGame(const std::string& nome, const std::string& raca, const std::string& classe) {
    characters_.setShader(env_.litShader());
    montariasFx_.setShader(env_.litShader());  // [montarias]
    resetRealms();  // [eldoria] jogo novo sempre começa no Nexo
    buildWorld(data_.cidade.mundo.seed);
    const Vec3 spawn = city_.spawnPoint();
    // Começa olhando para a rua mais próxima (não para a parede).
    float yaw = 0.0f;
    float melhor = 1e9f;
    for (const Street& r : city_.ruas) {
        const Vec3 c = r.rolamento.center();
        const Vec3 alvo = r.aoLongoDeX ? Vec3{spawn.x, 0.0f, c.z} : Vec3{c.x, 0.0f, spawn.z};
        const float d = distanceXZ(alvo, spawn);
        if (d > 0.5f && d < melhor && r.area.contains(alvo)) {
            melhor = d;
            yaw = yawFromDirection(alvo - spawn);
        }
    }
    spawnPlayer(nome, raca, classe, spawn, yaw);
    glossario_.clear();  // [glossario] antes do kit: os itens iniciais já entram
    newInventory(raca);  // [inventario]
    resetChest(Json());  // [comercio]
    ultimaRaca_ = raca;
    flags_.clear();
    hud_.reset();
    resetMissoes(Json());  // [missoes]
    reputacao_.reset(world_.player()->faccaoId);  // [reputacao]
    // [finais] o jogo novo não apaga os finais já vistos pelos outros personagens
    Json campanhaNova;
    if (const std::set<std::string> vistos = finaisVistos(); !vistos.empty()) {
        campanhaNova = Json{{"finais", std::vector<std::string>(vistos.begin(), vistos.end())}};
    }
    savePath_ = novoSavePath(dataDir_);  // personagem novo, save novo: os anteriores ficam
    resetCampanha(campanhaNova);  // [campanha]
    resetProgressao({});  // [progressao]
    dropPity_.clear();  // [#95]
    coletados_.clear();  // [coletaveis]
    destinos_.clear();   // [rota]
    distritoAtual_.clear();
    if (flow_.current() != Screen::Jogo) {
        if (flow_.current() == Screen::MenuPrincipal) flow_.handle(FlowEvent::Continuar);
        else flow_.handle(FlowEvent::Comecar);
    }
    // Começar já é um bom ponto de save: o Continuar passa a funcionar.
    if (debugShot_.empty()) saveGame(nullptr);
}

// [classes] #146: antes de abrir um save que ainda não escolheu a classe, oferece a escolha.
void Game::continuarOuEscolherClasse() {
    auto s = readSave(savePath_);
    if (s) normalizeSave(*s, data_);
    if (!s || !precisaEscolherClasse(*s, data_)) {
        continueGame();
        return;
    }
    flow_.handle(FlowEvent::NovoJogo);
    creation_.enter(data_, characters_, s->nomeJogador, s->racaId, s->classeId, ui::CharacterCreation::Modo::SoClasse,
                    s->progresso);
}

void Game::confirmarClasse() {
    std::string err;
    auto s = readSave(savePath_, &err);
    if (s) normalizeSave(*s, data_);
    if (!s || !escolherClasse(*s, data_, creation_.classeId()) || !writeSave(savePath_, *s, &err)) {
        TraceLog(LOG_WARNING, "save: classe não gravada: %s", err.c_str());
    }
    flow_.handle(FlowEvent::Voltar);
    continueGame();
}

bool Game::continueGame() {
    std::string err;
    auto s = readSave(savePath_, &err);
    if (s && normalizeSave(*s, data_)) TraceLog(LOG_INFO, "save: campos ausentes migrados para o padrão");
    if (!s) {
        TraceLog(LOG_WARNING, "save: %s", err.c_str());
        enterMainMenu();
        return false;
    }
    characters_.setShader(env_.litShader());
    montariasFx_.setShader(env_.litShader());  // [montarias]
    resetRealms();
    portalNet_.clear();  // [portais] refaz a rede com as descobertas do save
    realm_.fromJson(s->extra.value("mundos", Json()), data_.mundos);  // [eldoria] saves antigos abrem no Nexo
    buildWorld(s->seedMundo);  // mesmo seed = mesma cidade
    // applySave já cria o jogador com nome, raça e facção do save. Antes o jogador era
    // recriado de novo com referências ao antigo (já removido): raça vazia = humano sem roupa.
    applySave(world_, *s, &data_.faccoes);
    if (Entity* p = world_.player()) {  // posição fora do mapa ou dentro de prédio: volta ao ponto de partida
        const Vec3 segura = layout().posicaoSegura(p->pos);
        if (segura.x != p->pos.x || segura.z != p->pos.z) {
            TraceLog(LOG_WARNING, "save: posição inválida no mundo atual, voltando ao ponto de partida");
            p->pos = Vec3{segura.x, p->pos.y > 3.0f ? p->pos.y : 0.15f, segura.z};
            p->vel = Vec3{};
        }
    }
    rift_.setFechadas(s->extra.value("fendas", Json::object()).value("fechadas", 0));  // [fendas]
    setupPlayerCamera();
    if (Entity* p = world_.player()) {  // nível, inventário, vida e energia do save
        restoreProgress(*p, s->progresso, &data_);  // [progressao]
        glossario_.fromJson(s->extra.value("glossario", Json::object()));  // [glossario]
        dropPity_.fromJson(s->extra.value("drops", Json::object()));  // [#95] save antigo: começa em zero
        coletados_ = collectedFromJson(s->extra.value("coletaveis", Json()));  // [coletaveis]
        destinos_.clear();  // [rota]
        const Json marcados = s->extra.value("destinos", Json::object());
        for (const auto& [mundo, v] : marcados.items()) {
            if (v.is_array() && v.size() == 2 && v[0].is_number() && v[1].is_number()) {
                destinos_[mundo] = Vec3{v[0].get<float>(), 0.0f, v[1].get<float>()};
            }
        }
        resetChest(s->extra.value("bau", Json()));  // [comercio] save antigo: baú vazio
        loadInventory(s->inventario);  // [inventario] antes da vida: o equipamento muda a vida máxima
        if (s->vida > 0.0f) p->stats.vida = std::min(s->vida, p->stats.vidaMax);
        p->stats.energia = std::min(s->energia, p->stats.energiaMax);
    }
    {  // [interiores] salvou dentro de um prédio: volta para lá; se ele não existe mais, fica na calçada
        Vec3 pos;
        float yaw = 0.0f;
        const int i = interiorFromJson(s->extra.value("interior", Json()), predios_, catalogoAtual(), pos, yaw);
        if (i >= 0) enterInterior(i, pos, yaw);
    }
    flags_.clear();
    if (s->extra.contains("flags") && s->extra["flags"].is_array()) {
        for (const auto& f : s->extra["flags"]) {
            if (f.is_string()) flags_.insert(f.get<std::string>());
        }
    }
    resetMissoes(s->extra.value("missoes", Json()));  // [missoes] saves antigos abrem sem missões
    if (const Entity* p = world_.player()) {  // [reputacao] save antigo: refeita pelas missões concluídas
        reputacao_.fromJson(s->extra.value("reputacao", Json()), p->faccaoId, data_.missoes, missoes_);
    }
    resetCampanha(s->extra.value("campanha", Json()));  // [campanha] saves antigos abrem no Ato I
    ultimaRaca_ = s->racaId;
    hud_.reset();
    resetProgressao(s->descobertas);  // [progressao]
    distritoAtual_ = s->distritoAtual;
    flow_.handle(FlowEvent::Continuar);
    return true;
}

bool Game::saveGame(std::string* mensagem) {
    if (!world_.player()) return false;
    SaveData s = captureSave(world_, &data_.faccoes);
    updateDistrict();
    s.distritoAtual = distritoAtual_;
    if (arena_) s.posicao = voltaPos_;  // [chefe] o save nunca fica dentro da câmara
    if (const InteriorSite* sala = interiorAtual()) {  // [interiores] a posição do save é a calçada em frente à porta
        s.extra["interior"] = interiorToJson(*sala, s.posicao, s.yaw);
        s.posicao = sala->degrau;
        s.yaw = yawFromDirection(sala->normal);
    }
    s.seedMundo = city_.seed;  // [eldoria] a semente é sempre a da cidade; o mundo vai em extra["mundos"]
    s.extra["mundos"] = realm_.toJson();
    s.extra["flags"] = Json(std::vector<std::string>(flags_.begin(), flags_.end()));
    s.extra["missoes"] = missoes_.toJson();  // [missoes]
    s.extra["campanha"] = campanha_.toJson();  // [campanha]
    s.extra["reputacao"] = reputacao_.toJson();  // [reputacao]
    s.inventario = inventario_.toJson();  // [inventario]
    s.extra["bau"] = bau_.toJson();  // [comercio]
    s.extra["glossario"] = glossario_.toJson();  // [glossario]
    s.extra["fendas"] = Json{{"fechadas", rift_.fechadas()}};  // [fendas]
    s.extra["drops"] = dropPity_.toJson();  // [#95] pity: abates sem raro
    s.extra["coletaveis"] = collectedToJson(coletados_);  // [coletaveis]
    Json marcados = Json::object();  // [rota]
    for (const auto& [mundo, v] : destinos_) marcados[mundo] = {v.x, v.z};
    s.extra["destinos"] = marcados;
    s.descobertas.assign(descobertas_.begin(), descobertas_.end());  // [progressao]
    std::string err;
    const bool ok = writeSave(savePath_, s, &err);
    if (!ok) TraceLog(LOG_WARNING, "save: %s", err.c_str());
    if (mensagem) *mensagem = ok ? "Jogo salvo às " + horaAgora() : "Não foi possível salvar: " + err;
    return ok;
}

void Game::returnToMainMenu() {
    resetDriving();  // [pilotar] (antes do autosave: o jogador desce do veículo)
    if (world_.player()) {
        saveGame(nullptr);  // autosave ao sair para o menu
        setInterior(-1);    // [interiores] o menu mostra a rua
        leaveArena();       // [chefe] o menu mostra a mesma cidade: tira chefe e Sentinela
        characters_.forget(world_.playerId());
        world_.remove(world_.playerId());
    }
    conversa_.end(npcs_);
    inspecting_ = false;
    if (realm_.current() != data_.mundos.initial() || realm_.traveling()) {  // [eldoria] o menu mostra a cidade
        resetRealms();
        buildWorld(data_.cidade.mundo.seed);
    }
    flow_.handle(FlowEvent::MenuPrincipal);
    enterMainMenu();
}

void Game::openPause() {
    if (flow_.handle(FlowEvent::Voltar)) {
        pause_.enter();
        blur_.invalidate();  // captura o quadro congelado no próximo draw
    }
}

void Game::handleEscape() {
    switch (flow_.current()) {
    case Screen::Jogo:
        openPause();
        break;
    case Screen::Pausa:
        flow_.handle(FlowEvent::Voltar);
        sons_.back();
        break;
    case Screen::Opcoes:
        storeSettings();
        flow_.handle(FlowEvent::Voltar);
        sons_.back();
        if (flow_.current() == Screen::Pausa) pause_.enter();
        if (flow_.current() == Screen::MenuPrincipal) enterMainMenu();
        break;
    case Screen::CriacaoPersonagem:
        if (creation_.voltarPasso()) {  // [classes] do passo da classe para o da raça
            sons_.back();
            break;
        }
        characters_.setShader(env_.litShader());
        montariasFx_.setShader(env_.litShader());  // [montarias]
        flow_.handle(FlowEvent::Voltar);
        sons_.back();
        enterMainMenu();
        break;
    case Screen::Inventario:  // [inventario]
        if (glossarioAberto_ && glossarioUi_.typing()) {  // [glossario] Esc só sai da busca
            glossarioUi_.stopTyping();
            break;
        }
        glossarioAberto_ = false;
        diarioAberto_ = false;  // [missoes]
        negociando_ = false;    // [comercio]
        flow_.handle(FlowEvent::Voltar);
        sons_.back();
        break;
    case Screen::Mapa:  // [mapa]
        flow_.handle(FlowEvent::Voltar);
        sons_.back();
        break;
    case Screen::MenuPrincipal:
        break;
    }
}

// --- Frame -----------------------------------------------------------------------
void Game::updateInterface(float dt) {
    if (IsKeyPressed(KEY_F3)) {
        settings_.mostrarFps = !settings_.mostrarFps;
        storeSettings();
    }
    fade_ = ui::approach(fade_, 0.0f, 5.0f, dt);

    switch (flow_.current()) {
    case Screen::MenuPrincipal: {
        updateMenuCamera(dt);
        switch (mainMenu_.update(dt, &sons_)) {
        case ui::MainMenu::Action::NovoJogo:
            flow_.handle(FlowEvent::NovoJogo);
            enterCreation();
            break;
        case ui::MainMenu::Action::Continuar:
            if (mainMenu_.saveEscolhido() < saves_.size()) savePath_ = saves_[mainMenu_.saveEscolhido()];
            continuarOuEscolherClasse();
            break;
        case ui::MainMenu::Action::Opcoes:
            flow_.handle(FlowEvent::AbrirOpcoes);
            options_.enter(settings_);
            break;
        case ui::MainMenu::Action::Sair:
            flow_.handle(FlowEvent::Sair);
            break;
        case ui::MainMenu::Action::Nenhuma:
            break;
        }
        break;
    }
    case Screen::CriacaoPersonagem:
        switch (creation_.update(dt, data_, &sons_)) {
        case ui::CharacterCreation::Action::Voltar:
            handleEscape();
            break;
        case ui::CharacterCreation::Action::Comecar:
            if (creation_.modo() == ui::CharacterCreation::Modo::SoClasse) confirmarClasse();
            else startNewGame(creation_.nome(), creation_.racaId(), creation_.classeId());
            break;
        case ui::CharacterCreation::Action::Nenhuma:
            break;
        }
        break;
    case Screen::Opcoes: {
        if (!flow_.inGame()) updateMenuCamera(dt);
        const auto r = options_.update(dt, &sons_);
        if (r == ui::OptionsMenu::Result::Alterou) {
            settings_ = options_.settings();
            applySettings();
        } else if (r == ui::OptionsMenu::Result::Fechar) {
            handleEscape();
        }
        break;
    }
    case Screen::Pausa: {
        switch (pause_.update(dt, &sons_)) {
        case ui::PauseMenu::Action::Continuar:
            flow_.handle(FlowEvent::Voltar);
            break;
        case ui::PauseMenu::Action::Salvar: {
            std::string msg;
            const bool ok = saveGame(&msg);
            pause_.notifySaved(ok, msg);
            break;
        }
        case ui::PauseMenu::Action::Opcoes:
            flow_.handle(FlowEvent::AbrirOpcoes);
            options_.enter(settings_);
            break;
        case ui::PauseMenu::Action::MenuPrincipal:
            returnToMainMenu();
            break;
        case ui::PauseMenu::Action::Sair:
            saveGame(nullptr);
            flow_.handle(FlowEvent::Sair);
            break;
        case ui::PauseMenu::Action::Nenhuma:
            break;
        }
        break;
    }
    case Screen::Jogo:
        if (prologo_.active()) {  // [campanha] nada anda até o prólogo acabar
            updatePrologue(dt);
            break;
        }
        if (epilogo_.active()) {  // [finais]
            updateEpilogue(dt);
            break;
        }
        debugRota();   // [rota]
        updateRota();  // [rota]
        updateDistrict();
        hud_.update(dt, hudInfo());
        updateProgressao(dt);  // [progressao]
        updateMissoes(dt);  // [missoes]
        updateCampanha(dt);  // [campanha]
        if (IsKeyPressed(KEY_J) && !conversa_.active() && !inspecting_ && !telaPersonagemAberta()) openDiario();  // [missoes]
        if (IsKeyPressed(KEY_I) && !conversa_.active() && !inspecting_ && !telaPersonagemAberta()) openInventory();  // [inventario]
        if (IsKeyPressed(KEY_M) && !conversa_.active() && !inspecting_ && !telaPersonagemAberta()) openMap();  // [mapa]
        break;
    case Screen::Mapa:  // [mapa]
        if (IsKeyPressed(KEY_M)) {
            flow_.handle(FlowEvent::Mapa);
            sons_.back();
        } else {
            updateMapaClique();  // [rota]
        }
        break;
    case Screen::Inventario:  // [inventario]
        if (diarioAberto_) updateDiario(dt);  // [missoes]
        else updateInventory(dt);
        break;
    }

    if (flow_.changes() != flowChanges_) {
        // Escurece e clareia ao trocar de tela "de base"; janelas por cima não piscam.
        if (flow_.base() != ultimaBase_) fade_ = std::max(fade_, 0.85f);
        ultimaBase_ = flow_.base();
        flowChanges_ = flow_.changes();
    }

    // [inventario] WARLOCK_DEBUG_SCREEN=inventario abre o inventário depois de um tempo.
    // =forja abre a tela do ferreiro (#182), com os mesmos itens de amostra.
    if (!debugScreenDone_ && (debugScreen_ == "inventario" || debugScreen_ == "forja") && elapsed_ > debugShotTime_ * 0.4f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        // [inventario] prints: WARLOCK_DEBUG_ITENS=amostra (ou id,id,...) enche a mochila; WARLOCK_DEBUG_INVENTARIO=aba[,busca]
        if (const char* ids = std::getenv("WARLOCK_DEBUG_ITENS")) {
            std::string lista = ids;
            if (lista == "amostra") {
                lista = "lamina_eclipse,katana_monofilamento,sabre_runico,pistola_neon,jaqueta_kevlar,sobretudo_runico,visor_hud,tiara_runica,"
                        "nucleo_limiar,estilhaco_do_entremundo,anel_das_sete_luas,cristal_de_convergencia,bateria_de_mana,lente_de_runas,"
                        "nanogel_regenerador:4,granada_de_fenda:2,antidoto_universal:3,frasco_de_luz_lunar,cartao_acesso_limiar,fragmento_do_rito,"
                        "fio_cobre:6,circuito_queimado:3,cristal_arcano:2,fragmento_de_fenda:2,sucata_cromo:5";
            }
            size_t ini = 0;
            while (ini <= lista.size()) {
                size_t fim = lista.find(',', ini);
                if (fim == std::string::npos) fim = lista.size();
                std::string item = lista.substr(ini, fim - ini);
                int qtd = 1;
                if (const size_t dp = item.find(':'); dp != std::string::npos) {
                    qtd = std::max(1, std::atoi(item.c_str() + dp + 1));
                    item.resize(dp);
                }
                if (!item.empty()) inventario_.add(item, qtd);
                ini = fim + 1;
            }
            if (std::getenv("WARLOCK_DEBUG_FAVORITO")) inventario_.setFavorite("sobretudo_runico", true);
        }
        if (const char* v = std::getenv("WARLOCK_DEBUG_INVENTARIO")) {
            const std::string spec = v;
            const size_t vg = spec.find(',');
            inventarioUi_.setTab(std::atoi(spec.substr(0, vg).c_str()));
            if (vg != std::string::npos) inventarioUi_.setSearch(spec.substr(vg + 1));
        }
        if (debugScreen_ == "forja") {
            inventario_.earn(2000);
            openForge();
        } else {
            openInventory();
        }
    }
    // [comercio] WARLOCK_DEBUG_SCREEN=bau|loja abre a tela com itens de amostra (prints);
    // WARLOCK_DEBUG_LOJA=<npc> escolhe a loja.
    if (!debugScreenDone_ && (debugScreen_ == "bau" || debugScreen_ == "loja") && elapsed_ > debugShotTime_ * 0.4f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        for (const char* id : {"sucata_cromo", "fio_cobre", "nanomedkit", "lamina_eclipse", "visor_hud"}) inventario_.add(id, 3);
        for (const char* id : {"cristal_arcano", "circuito_queimado", "sabre_runico", "celula_energia"}) bau_.add(id, 4);
        inventario_.earn(900);
        const char* npc = std::getenv("WARLOCK_DEBUG_LOJA");
        if (debugScreen_ == "loja") openShop(npc ? npc : "");
        else openTrade(ui::TradeScreen::Modo::Bau);
    }
    // [glossario] WARLOCK_DEBUG_SCREEN=glossario abre o glossário; WARLOCK_DEBUG_GLOSSARIO=id,id
    // marca mobs/itens como descobertos antes (para prints).
    if (!debugScreenDone_ && debugScreen_ == "glossario" && elapsed_ > debugShotTime_ * 0.4f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        if (const char* ids = std::getenv("WARLOCK_DEBUG_GLOSSARIO")) {
            std::string lista = ids;
            for (size_t i = 0; i <= lista.size();) {
                const size_t f = std::min(lista.find(',', i), lista.size());
                const std::string id = lista.substr(i, f - i);
                if (data_.mobs.find(id)) glossario_.discoverMob(id);
                else glossario_.discoverItem(id);
                i = f + 1;
            }
        }
        openInventory();
        glossarioAberto_ = true;
        glossarioUi_.enter();
        // [lore] WARLOCK_DEBUG_CRONICA=n abre a aba CRÔNICAS na entrada n.
        if (const char* n = std::getenv("WARLOCK_DEBUG_CRONICA")) glossarioUi_.select(GlossaryCategory::Cronicas, std::atoi(n));
    }
    // [missoes] WARLOCK_DEBUG_SCREEN=diario abre o diário (WARLOCK_DEBUG_MISSAO=id,id inicia missões antes).
    if (!debugScreenDone_ && debugScreen_ == "diario" && elapsed_ > debugShotTime_ * 0.4f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        openDiario();
        // [reputacao] WARLOCK_DEBUG_DIARIO=2 abre na aba da reputação (0 = em andamento, 1 = histórico)
        if (const char* aba = std::getenv("WARLOCK_DEBUG_DIARIO")) diario_.selectTab(std::atoi(aba));
    }
    // [mapa] WARLOCK_DEBUG_SCREEN=mapa abre o mapa (prints).
    if (!debugScreenDone_ && debugScreen_ == "mapa" && elapsed_ > debugShotTime_ * 0.4f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        openMap();
    }
    // Depuração: WARLOCK_DEBUG_SCREEN=pausa abre a pausa depois de um tempo.
    if (!debugScreenDone_ && debugScreen_ == "pausa" && elapsed_ > debugShotTime_ * 0.6f &&
        flow_.current() == Screen::Jogo) {
        debugScreenDone_ = true;
        openPause();
        std::string msg;
        saveGame(&msg);
        pause_.notifySaved(true, msg);
    }
}

void Game::updateMenuCamera(float dt) {
    // Câmera lenta orbitando o centro da cidade, alta o bastante para ver os letreiros.
    menuOrbit_ += dt * 0.045f;
    const Vec3 c = city_.spawnPoint();
    const float raio = 46.0f;
    menuCam_.target = Vector3{c.x, 9.0f + 2.0f * std::sin(menuOrbit_ * 0.7f), c.z};
    menuCam_.position = Vector3{c.x + std::sin(menuOrbit_) * raio, 17.0f, c.z + std::cos(menuOrbit_) * raio};
    menuCam_.up = Vector3{0, 1, 0};
    menuCam_.fovy = 55.0f;
    menuCam_.projection = CAMERA_PERSPECTIVE;
}

void Game::updateDistrict() {
    const Entity* p = world_.player();
    if (!p || arena_ || interior_ >= 0) return;  // [chefe] a câmara não é distrito (nem rende XP de descoberta)
    if (const District* d = layout().districtAt(p->pos)) distritoAtual_ = d->id;
}

void Game::rebuildMinimap() {
    ui::Minimap& m = hud_.minimap();
    m.clear();
    for (const Street& r : layout().ruas) {
        m.addShape({r.area.x0, r.area.z0, r.area.x1, r.area.z1, Color{28, 30, 48, 235}});
    }
    for (const RectXZ& r : layout().cruzamentos) m.addShape({r.x0, r.z0, r.x1, r.z1, Color{34, 36, 58, 235}});
    for (const Block& b : layout().quarteiroes) {
        const District* d = b.distrito >= 0 && b.distrito < static_cast<int>(layout().distritos.size())
                                ? &layout().distritos[static_cast<size_t>(b.distrito)]
                                : nullptr;
        const Color c = d ? districtColor(*d) : ui::cor::Ciano;
        m.addShape({b.calcada.x0, b.calcada.z0, b.calcada.x1, b.calcada.z1, ui::withAlpha(c, 0.22f)});
    }
    for (const Platform& t : layout().plataformas) {  // [eldoria] terraços da fortaleza
        const District* d = t.distrito >= 0 && t.distrito < static_cast<int>(layout().distritos.size())
                                ? &layout().distritos[static_cast<size_t>(t.distrito)]
                                : nullptr;
        const Color c = d ? districtColor(*d) : ui::cor::Ciano;
        m.addShape({t.area.x0, t.area.z0, t.area.x1, t.area.z1, ui::withAlpha(c, 0.3f)});
    }
    for (const Placement& pl : layout().instancias) {
        if (pl.tipo != PlacementKind::Predio) continue;
        const AABB& a = pl.colide ? pl.colisao : pl.caixa;
        const District* d = pl.distrito >= 0 && pl.distrito < static_cast<int>(layout().distritos.size())
                                ? &layout().distritos[static_cast<size_t>(pl.distrito)]
                                : nullptr;
        const Color c = d ? districtColor(*d) : ui::cor::Ciano;
        m.addShape({a.min.x, a.min.z, a.max.x, a.max.z, ui::lerpColor(Color{40, 44, 78, 255}, c, 0.35f)});
    }
}

// [mapa] Sem mapa na câmara do chefe, durante a travessia ou com o menu de portais.
void Game::openMap() {
    if (arena_ || realm_.traveling() || portalMenu_ || hud_.minimap().empty()) return;
    if (flow_.handle(FlowEvent::Mapa)) sons_.confirm();
}

ui::MapScreen::Info Game::mapaInfo() const {
    ui::MapScreen::Info in;
    const Entity* p = world_.player();
    if (!p) return in;
    in.mapa = &hud_.minimap();
    in.pontos = hudInfo().pontos;  // os mesmos marcadores do minimapa
    in.titulo = emEldoria() ? "Eldoria" : "Nexo";
    const Vec3 aqui = posNoMapa(p->pos);  // [interiores] dentro de um prédio, a porta dele
    in.px = aqui.x;
    in.pz = aqui.z;
    in.playerYaw = p->yaw;
    if (destino()) in.distancia = routeLength(rota_);  // [rota]
    for (const InteriorSite& s : predios_) in.lugares.push_back({s.def->letreiro, s.porta.x, s.porta.z, rgb(s.def->cor)});
    // Nome de cada distrito no centro dos seus quarteirões.
    const auto& distritos = layout().distritos;
    for (size_t i = 0; i < distritos.size(); ++i) {
        float x = 0.0f, z = 0.0f;
        int n = 0;
        for (const Block& b : layout().quarteiroes) {
            if (b.distrito != static_cast<int>(i)) continue;
            x += (b.calcada.x0 + b.calcada.x1) * 0.5f;
            z += (b.calcada.z0 + b.calcada.z1) * 0.5f;
            ++n;
        }
        if (n > 0) in.distritos.push_back({distritos[i].nome, x / n, z / n, districtColor(distritos[i])});
    }
    return in;
}

ui::Hud::Info Game::hudInfo() const {
    ui::Hud::Info in;
    const Entity* p = world_.player();
    if (!p) return in;
    in.nome = p->nome;
    // [armas] as dicas mostram os golpes da arma empunhada (corte, tiro...)
    {
        const CombatDefs& c = data_.combate;
        const WeaponDef* w = c.find(p->combate.arma);
        const StrikeStyle* st = w ? c.findStyle(w->estilo) : nullptr;
        const StrikeRules& r = st ? st->regras : c.golpesRegras;
        auto nome = [&](const std::string& id, const char* padrao) {
            const StrikeDef* s = c.findStrike(id);
            if (!s) return std::string(padrao);
            std::string n = s->nome;
            for (char& ch : n) {
                if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
            }
            return n;
        };
        in.golpeLeve = nome(r.leve, "murro");
        in.golpeForte = nome(r.forte, "chute");
    }
    if (const RaceDef* r = data_.racas.find(p->racaId)) {
        in.raca = r->nome;
        in.corRaca = Color{r->cor[0], r->cor[1], r->cor[2], 255};
    }
    in.vida = p->stats.vida;
    in.vidaMax = p->stats.vidaMax;
    in.energia = p->stats.energia;
    in.energiaMax = p->stats.energiaMax;
    if (arena_) {  // [chefe]
        in.distritoNome = arena_->titulo;
    } else if (const InteriorSite* s = interiorAtual()) {  // [interiores]
        in.distritoNome = s->def->nome;
        in.corDistrito = rgb(s->def->cor);
    } else if (const District* d = layout().districtAt(p->pos)) {
        in.distritoId = d->id;
        in.distritoNome = d->nome;
        in.corDistrito = districtColor(*d);
    }
    if (alvoPortal_ >= 0 && !realm_.traveling() && alvoChao_ == 0 && alvoInteracao_ == kInvalidEntity) {  // [eldoria]
        const PortalInfo* po = portalNet_.find(realm_.current(), alvoPortal_);  // [portais]
        if (po && po->estado == PortalState::Selado) in.prompt = data_.portais.texts().promptSelado;
        else in.prompt = emEldoria() ? data_.mundos.texts().promptVoltar : data_.mundos.texts().promptAtravessar;
    } else if (conduzindo_.active()) {  // [pilotar] parado, lembra como sair
        const Vehicle* v = traffic_.find(conduzindo_.id);
        if (v && std::fabs(v->vel) < 1.0f) {
            in.prompt = "Sair do veículo";
            in.teclaPrompt = "F";
        }
    } else if (alvoVeiculo_ != 0 && alvoChao_ == 0 && alvoInteracao_ == kInvalidEntity) {
        if (const Vehicle* v = traffic_.find(alvoVeiculo_)) {
            const VehicleType& t = traffic_.type(*v);
            const RaceDef* r = data_.racas.find(p->racaId);
            in.prompt = r && !t.aceitaPiloto(r->sintetico) ? r->nome + " não dirige carros" : "Dirigir " + t.nome;
            in.teclaPrompt = "F";
        }
    } else if (const GroundItem* g = alvoChao_ ? chao_.find(alvoChao_) : nullptr) {  // [chao]
        const ItemDef* d = data_.itens.find(g->item);
        in.prompt = "Pegar " + (d ? d->nome : g->item) + (g->qtd > 1 ? " x" + std::to_string(g->qtd) : std::string());
        if (const Entity* jog = world_.player()) {  // [#95] vários itens ao alcance: R pega tudo
            const size_t n = chao_.allNear(jog->pos, data_.itens.config().raioColeta, world_.playerId()).size();
            if (n > 1) in.prompt += "   ·   R: pegar tudo (" + std::to_string(n) + ")";
        }
    } else if (alvoInteracao_ != kInvalidEntity && !conversa_.active()) {
        if (const Entity* n = world_.get(alvoInteracao_)) in.prompt = "Falar com " + n->nome;
    } else if (fauna_.tame().ativa) {  // [fauna]
        const Entity* n = world_.get(fauna_.tame().alvo);
        const int pct = static_cast<int>(std::lround(fauna_.tame().progresso * 100.0f));
        in.prompt = std::string(fauna_.tame().calmo ? "Domando " : "Fique calmo: ") + (n ? n->nome : std::string()) + " " +
                    std::to_string(pct) + "%";
    } else if (bauAoAlcance_) {  // [comercio]
        in.prompt = "Abrir baú";
    } else if (alvoPorta_) {  // [interiores]
        in.prompt = interiorAtual() ? data_.interiores.texts().sair : predios_[static_cast<size_t>(portaAlvo_)].def->promptEntrar;
    } else if (alvoDoma_ != kInvalidEntity) {
        if (const Entity* n = world_.get(alvoDoma_)) in.prompt = "Domar " + n->nome;
    }
    // [habilidades] barra (teclas 1 a 4) e passiva
    for (const AbilityDef* a : data_.habilidades.forRace(p->racaId)) {
        if (a->tipo != AbilityKind::Passiva || a->nivel > p->progresso.nivel) continue;
        in.passiva += (in.passiva.empty() ? "" : ", ") + a->nome;
        in.corPassiva = Color{a->cor[0], a->cor[1], a->cor[2], 255};
    }
    for (const AbilityDef* a : AbilitySystem::loadout(world_, *p)) {
        ui::Hud::Info::Habilidade h;
        h.vazia = a == nullptr;
        if (a) {
            h.nome = a->nome;
            h.cor = Color{a->cor[0], a->cor[1], a->cor[2], 255};
            h.icone = abilityIcon(*a);
            h.nivel = a->nivel;
            h.bloqueada = p->progresso.nivel < a->nivel;
            h.recarga = AbilitySystem::cooldown(*p, a->id);
            h.recargaTotal = AbilitySystem::recharge(world_, *p, *a);
            h.semEnergia = p->stats.energia < AbilitySystem::cost(world_, *p, *a);
            if (a->efeito.duracao > 0.0f) h.ativa = AbilitySystem::buffLeft(*p, a->id) / a->efeito.duracao;
        }
        in.habilidades.push_back(std::move(h));
    }
    if (const BreathDef* b = MountBreath::defFor(world_, *p)) {  // [sopro] só montado em quem cospe fogo
        ui::Hud::Info::Habilidade h;
        h.nome = b->nome;
        h.tecla = "Clique";
        h.cor = Color{b->cor[0], b->cor[1], b->cor[2], 255};
        h.icone = AbilityIcon::Fogo;
        h.nivel = b->nivel;
        h.bloqueada = !MountBreath::unlocked(*p, *b);
        h.recarga = p->montaria.sopro.recarga;
        h.recargaTotal = b->recarga;
        h.semEnergia = p->stats.energia < b->energia;
        h.ativa = p->montaria.sopro.fase == BreathPhase::Nenhuma ? 0.0f : 1.0f;
        in.habilidades.push_back(std::move(h));
    }
    in.mostrarFps = settings_.mostrarFps;
    in.minimapa = !arena_ && interior_ < 0 && !hud_.minimap().empty();  // [chefe] sem mapa lá embaixo
    in.px = p->pos.x;
    in.pz = p->pos.z;
    in.playerYaw = p->yaw;
    in.cameraYaw = camera_.yaw();
    for (const NpcState& s : npcs_.npcs()) {
        const Entity* e = world_.get(s.entity);
        if (!e || interiorAt(predios_, e->pos) >= 0) continue;  // [interiores] quem está num prédio não aparece
        const bool alvo = s.entity == alvoInteracao_;
        in.pontos.push_back({e->pos.x, e->pos.z, alvo ? Color{255, 255, 255, 255} : ui::cor::Magenta, alvo ? 1.6f : 1.0f});
    }
    if (temComercio_) {  // [comercio] baú no minimapa (o vendedor já aparece como NPC)
        in.pontos.push_back({comercio_.bau.x, comercio_.bau.z, ui::cor::Ambar, 1.3f});
    }
    for (const InteriorSite& s : predios_) {  // [interiores] portas
        ui::Minimap::Dot d{s.porta.x, s.porta.z, rgb(s.def->cor), 1.2f};
        d.porta = true;
        in.pontos.push_back(d);
    }
    for (const GroundItem& g : chao_.all()) {  // [coletaveis] só de perto: descobrir faz parte
        const ItemDef* d = g.ponto.empty() ? nullptr : data_.itens.find(g.item);
        if (d && distanceXZ(g.pos, p->pos) <= data_.coletaveis.revelar()) {
            in.pontos.push_back({g.pos.x, g.pos.z, ui::rarityColor(d->raridade), 1.4f});
        }
    }
    for (const ActiveRift& r : rift_.ativas()) {  // [fendas] ícone pulsante do portal instável no minimapa
        in.pontos.push_back({r.site.pos.x, r.site.pos.z, Color{r.def->cor[0], r.def->cor[1], r.def->cor[2], 255},
                             2.4f + 0.5f * std::sin(static_cast<float>(elapsed_) * 6.0f)});
    }
    // [portais] ícone dos portais descobertos no minimapa (cor do estado)
    for (const PortalInfo& po : portalNet_.realm(realm_.current())) {
        if (!realm_.discovered(po.mundo, po.indice)) continue;
        Color c = Color{155, 107, 255, 255};
        if (po.estado == PortalState::Instavel) c = Color{255, 77, 109, 255};
        else if (po.estado == PortalState::Selado) c = Color{120, 128, 160, 255};
        ui::Minimap::Dot d{po.pos.x, po.pos.z, c, 1.0f};
        d.portal = true;
        in.pontos.push_back(d);
    }
    if (Vec3 alvo; objectivePoint(alvo)) {  // [missoes] objetivo atual, preso à borda quando está longe
        ui::Minimap::Dot d{alvo.x, alvo.z, ui::cor::Ambar, 1.5f};
        d.objetivo = true;
        in.pontos.push_back(d);
    }
    if (const Vec3* alvo = destino()) {  // [rota] por cima de tudo, presa à borda quando está longe
        ui::Minimap::Dot d{alvo->x, alvo->z, ui::cor::Rota, 1.5f};
        d.destino = true;
        in.pontos.push_back(d);
    }
    return in;
}

void Game::drawInterface() {
    const Screen atual = flow_.current();
    const Screen base = flow_.base();
    const std::string versao = std::string(kGameName) + " " + kVersion;
    ClearBackground(ui::cor::Fundo);

    if (base == Screen::CriacaoPersonagem) {
        creation_.draw(fonts_, data_, characters_);
    } else if (base == Screen::MenuPrincipal) {
        drawCityScene();
        if (atual == Screen::MenuPrincipal) {
            mainMenu_.draw(fonts_, versao);
        } else {
            ui::drawVignette(0.92f);
            ui::drawGameTitle(fonts_, Vector2{120 * ui::uiScale(), ui::screenH() * 0.5f - 250 * ui::uiScale()},
                              104 * ui::uiScale(), elapsed_, 0.35f);
        }
    } else if (flow_.simulationPaused() && atual != Screen::Inventario && atual != Screen::Mapa) {
        if (!blur_.hasCapture()) {
            blur_.beginCapture();
            drawCityScene();
            blur_.endCapture();
        }
        pause_.draw(fonts_, blur_, atual == Screen::Pausa);
    } else {
        drawCityScene();
        static const bool soCena = std::getenv("WARLOCK_DEBUG_DIRIGIR_ANDA") != nullptr;  // prints das rodas
        if (soCena) return;
        const bool hudVisivel = !conversa_.active() && !telaPersonagemAberta() && atual != Screen::Inventario && atual != Screen::Mapa && !historiaNaTela();
        if (hudVisivel) hud_.draw(fonts_, hudInfo());  // [progressao] ficha esconde o HUD
        if (hudVisivel) riftHud_.draw(fonts_, riftHudInfo(), static_cast<float>(elapsed_));  // [fendas]
        if (hudVisivel) xpHud_.draw(fonts_, xpHudInfo());  // [progressao]
        if (hudVisivel) missoesHud_.draw(fonts_, missoesHudInfo());  // [missoes]
        if (hudVisivel) drawBossHud();  // [chefe]
        if (campaignBannerVisible()) atoBanner_.draw(fonts_);  // [campanha]
        drawNpcUi();
        drawPortalMenu();  // [portais]
        ficha_.draw(fonts_, fichaInfo());  // [progressao]
        if (habilidadesUi_.isOpen()) habilidadesUi_.draw(fonts_, habilidadesInfo());  // [habilidades]
        if (atual == Screen::Inventario) {  // [inventario]
            if (diarioAberto_) diario_.draw(fonts_, diarioContext());  // [missoes]
            else if (glossarioAberto_) glossarioUi_.draw(fonts_, {&glossario_, &data_});  // [glossario]
            else if (negociando_) tradeUi_.draw(fonts_, tradeContext());  // [comercio]
            else inventarioUi_.draw(fonts_, inventoryContext());
        }
        combatFx_.draw(uiFont_, camera_.camera(), world_, npcs_, data_.combate.regras);  // [combate]
        if (atual == Screen::Mapa) mapaUi_.draw(fonts_, mapaInfo(), static_cast<float>(elapsed_));  // [mapa] por cima de tudo
    }
    if (atual == Screen::Jogo) { prologo_.draw(fonts_); epilogo_.draw(fonts_); }  // [campanha] [finais]
    if (atual == Screen::Opcoes) options_.draw(fonts_);
    if (flow_.inGame()) drawTravelOverlay();  // [eldoria] vórtice e tela de carregamento
    if (fade_ > 0.005f) {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), ui::withAlpha(ui::cor::Fundo, fade_));
    }
}

// Quadros em sequência com o tempo do jogo fixo em 1/30 s por quadro, para GIFs em máquina lenta:
// WARLOCK_DEBUG_SHOT=<prefixo> WARLOCK_DEBUG_SHOT_TIME=<início> WARLOCK_DEBUG_QUADROS=<N> grava <prefixo>0000.png...
void Game::debugFrames() {
    if (quadros_ <= 0 || debugShot_.empty() || elapsed_ <= debugShotTime_) return;
    const int w = GetRenderWidth(), h = GetRenderHeight();
    Image img{rlReadScreenPixels(w, h), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    ExportImage(img, TextFormat("%s%04d.png", debugShot_.c_str(), quadro_));
    UnloadImage(img);
    if (++quadro_ >= quadros_) quit_ = true;
}

void Game::debugScreenshot() {
    if (debugShot_.empty() || quadros_ > 0 || elapsed_ <= debugShotTime_) return;
    // [habilidades] WARLOCK_DEBUG_SHOT_HAB=1 espera a próxima habilidade usada, para o print pegar o efeito
    if (std::getenv("WARLOCK_DEBUG_SHOT_HAB")) {
        static const uint32_t antes = world_.player() ? world_.player()->habilidades.usos : 0;
        static float uso = -1.0f;
        if (uso < 0.0f && world_.player() && world_.player()->habilidades.usos != antes) uso = elapsed_;
        if (uso < 0.0f || elapsed_ - uso < 0.2f) return;
    }
    // TakeScreenshot da raylib 5.5 erra o tamanho com escala de DPI no Windows.
    const int w = GetRenderWidth();
    const int h = GetRenderHeight();
    unsigned char* px = rlReadScreenPixels(w, h);
    Image img{px, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    ExportImage(img, debugShot_.c_str());
    UnloadImage(img);
    if (bench_) writeBench();  // [arcano]
    quit_ = true;
}

} // namespace warlock
