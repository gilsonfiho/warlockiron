#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "route/Route.hpp"
#include "raylib.h"

// [jogabilidade]
#include "camera/ThirdPersonCamera.hpp"
#include "character/CharacterRenderer.hpp"
#include "input/PlayerInput.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

// [cidade]
#include "city/CityLayout.hpp"
#include "city/CityRenderer.hpp"
#include "city/InspectCamera.hpp"
#include "interior/Interior.hpp"
#include "interior/InteriorRenderer.hpp"
#include "realm/EldoriaGenerator.hpp"
#include "realm/Realm.hpp"
#include "render/Environment.hpp"
// [interface]
#include "flow/ScreenFlow.hpp"
#include "settings/Settings.hpp"
#include "ui/AbilityScreen.hpp"
#include "ui/CharacterCreation.hpp"
#include "ui/Hud.hpp"
#include "ui/MapScreen.hpp"
#include "ui/MainMenu.hpp"
#include "ui/OptionsMenu.hpp"
#include "ui/PauseMenu.hpp"
#include "ui/ScreenBlur.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"
// [npcs]
#include "dialogue/Dialogue.hpp"
#include "npc/DialogueUI.hpp"
#include "npc/Interaction.hpp"
#include "npc/NpcOverlay.hpp"
#include "npc/NpcSystem.hpp"
// [npcs] fim
// [progressao]
#include "progression/Progression.hpp"
#include "ui/Progressao.hpp"
#include "ui/RiftHud.hpp"
// [progressao] fim
// [combate]
#include "combat/CombatOverlay.hpp"
#include "combat/ProjectileFx.hpp"
#include "ability/AbilityFx.hpp"
#include "traffic/Traffic.hpp"
#include "traffic/TrafficRenderer.hpp"
#include "mount/BreathFx.hpp"
#include "mount/MountBreath.hpp"
#include "mount/MountRenderer.hpp"
#include "ability/AbilitySystem.hpp"
#include "combat/CombatSystem.hpp"
#include "fauna/FaunaSystem.hpp"
#include "mob/MobSystem.hpp"
#include "rift/RiftSystem.hpp"
// [combate] fim
// [arcano]
#include "arcano/ArcanoDefs.hpp"
#include "arcano/ArcanoRenderer.hpp"
// [arcano] fim
// [inventario]
#include "item/GroundLoot.hpp"
#include "item/Inventory.hpp"
#include "render/ChestRenderer.hpp"
#include "ui/TradeScreen.hpp"
#include "ui/InventoryScreen.hpp"
#include "glossary/Glossary.hpp"  // [glossario]
#include "ui/GlossaryScreen.hpp"
#include "boss/Boss.hpp"  // [chefe]
#include "campaign/Campaign.hpp"  // [campanha]
#include "quest/Quest.hpp"  // [missoes]
#include "ui/AtoBanner.hpp"  // [campanha]
#include "ui/Epilogo.hpp"  // [finais]
#include "ui/Prologo.hpp"
#include "ui/Missoes.hpp"
// [inventario] fim
// [audio]
#include "audio/AudioSystem.hpp"
// [audio] fim

namespace warlock {

// Liga backend (simulação) e frontend (raylib). Cada frame:
// 1) lê input e converte em comandos para o backend,
// 2) avança a simulação com passo fixo,
// 3) desenha o estado atual.
class Game {
public:
    Game();
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    int run();

private:
    void update(float dt);
    void fixedUpdate(float dt);
    void draw();

    // [jogabilidade]
    void loadContent();       // dados, modelos, iluminação, NPCs e diálogos
    void readDebugEnv();
    void spawnPlayer(std::string nome, std::string raca, std::string classe, Vec3 pos, float yaw);
    void setupPlayerCamera();  // câmera atrás do jogador já criado

    // [cidade]
    void buildWorld(uint64_t seed);  // gera o mundo atual (cidade ou Eldoria) e repõe NPCs
    // [eldoria] mundos e travessia dos portais (GameMundos.cpp)
    bool emEldoria() const;
    const CityLayout& layout() const;     // mundo atual
    fe::CityRenderer& renderer();         // cenário do mundo atual
    void loadRealmScenery();              // gera e carrega o cenário do mundo atual, se preciso
    void updateRealms(float dt);          // avança a travessia e acha o portal ao alcance
    void startTravel();                   // E perto de um portal: viagem rápida ou travessia
    void crossPortal(const PortalInfo* info);  // atravessa para o mundo ligado
    // [portais] rede de portais, descoberta e viagem rápida (#46)
    void buildPortalNet();                // portais de todos os mundos (estado, nome, posição)
    void discoverNearbyPortals();         // chegar perto de um portal o descobre
    bool updatePortalMenuFrame();         // W/S e E no menu de destinos
    void teleportToPending();             // fim da viagem rápida no mesmo mundo
    void leaveVehicleForTravel();
    void openPortalMenu(const PortalInfo& origem, const std::vector<TravelOption>& opcoes);
    void startFastTravel(const std::string& origemId, const std::string& destinoId);
    void updatePortalSound(float dt);     // zumbido dos portais instáveis
    void drawPortalMenu() const;
    void switchRealm(const std::string& destino);
    void drawTravelOverlay() const;
    void debugRealms();  // WARLOCK_DEBUG_MUNDO / WARLOCK_DEBUG_PORTAL (prints)
    void resetRealms();                   // volta à cidade (novo jogo, menu)
    void drawCityScene();
    const Camera3D& activeCamera() const;
    // [audio] GameAudio.cpp
    void initAudio();
    void applyAudioVolumes();
    void updateAudio(float dt);
    void audioSwing(EntityId atacante);
    void audioCombatEvent(const CombatEvent& ev);

    // [interface] telas, HUD, opções e save (GameInterface.cpp)
    void initInterface();
    void shutdownInterface();
    void updateInterface(float dt);
    void handleEscape();
    void drawInterface();
    void enterMainMenu();
    void enterCreation();
    // [classes] classe vazia = a padrão da raça, marcada como ainda não escolhida.
    void startNewGame(const std::string& nome, const std::string& raca, const std::string& classe = {});
    bool continueGame();
    void continuarOuEscolherClasse();  // [classes] Continuar do menu (#146)
    void confirmarClasse();
    bool saveGame(std::string* mensagem);
    void returnToMainMenu();
    void openPause();
    void applySettings();
    void storeSettings();
    void updateMenuCamera(float dt);
    void updateDistrict();
    void rebuildMinimap();
    void openMap();  // [mapa] tecla M
    fe::ui::MapScreen::Info mapaInfo() const;
    // [rota] destino marcado no mapa (um por mundo) e o caminho até ele
    void resetRota();
    void setDestino(const Vec3& pos);
    void clearDestino();
    const Vec3* destino() const;
    void updateRota();
    void updateMapaClique();
    void debugRota();
    fe::ui::Hud::Info hudInfo() const;
    std::set<std::string> finaisVistos() const;  // [finais] de todos os personagens salvos
    void debugScreenshot();
    void debugFrames();  // WARLOCK_DEBUG_QUADROS=N: grava N quadros a 30 por segundo de jogo (GIFs)
    // [npcs]
    void initNpcs();
    void updateNpcs(float dt);
    bool dentroDoRaio(const Entity& e) const;  // culling por distância da câmera
    void drawNpcUi() const;
    void debugNpcs();  // WARLOCK_DEBUG_NPC / WARLOCK_DEBUG_DIALOGO (prints)
    // [npcs] fim
    // [combate]
    void handleCombatEvents();
    void debugCombat();  // WARLOCK_DEBUG_COMBATE: leva o jogador a um hostil e golpeia (prints)
    // [combate] fim
    // [mobs]
    void updateDriving(float dt, bool controla);  // [pilotar] F, comando e câmera (por frame)
    void fixedDriving(float dt);                  // [pilotar] guia o veículo e leva o jogador
    void enterVehicle(uint32_t id);
    void exitVehicle();
    void resetDriving();
    void drawRiders();                            // [pilotar] jogador e pilotos do tráfego à vista
    void updateDrivingAudio();
    void debugDriving();  // WARLOCK_DEBUG_DIRIGIR: entra no veículo mais perto e acelera; com um id de tipo, escolhe por ele (prints)
    void initMobs();
    void updateMobs(float dt);
    // [fauna] animais místicos de Eldoria: IA, ciclo lunar e doma (GameFauna.cpp)
    void initFauna();
    void updateFauna(float dt);
    void handleTameKey();
    std::set<std::string> montariasDomadas() const;
    // [fendas] eventos de fenda (GameFendas.cpp)
    void initRifts();
    void updateRifts(float dt);
    void updateRiftPortals();  // tinge e faz tremer o portal da fenda aberta (usa o visual dos portais da #46)
    void debugRifts();  // WARLOCK_DEBUG_FENDA=<id|1>: abre uma fenda e leva o jogador perto (prints)
    fe::ui::RiftHud::Info riftHudInfo() const;
    // [fendas] fim
    void pickUpLoot();         // [chao] E perto de um item caído
    void debugLoot();          // [#95] WARLOCK_DEBUG_LOOT=1: um item de cada raridade no chão
    void pickUpAllLoot();      // [#95] R: pega tudo o que está ao alcance (respeita espaço e peso)
    // [#95] Solta o saque no chão com o brilho, a duração e a prioridade da raridade de cada item e
    // devolve as linhas do aviso (ordenadas da maior raridade para a menor).
    struct SaqueSolto {
        std::vector<fe::LinhaSaque> linhas;
        int melhor = -1;         // maior raridade que caiu (-1 = nada)
        bool semEspaco = false;  // a mochila não comporta tudo
    };
    SaqueSolto soltarSaque(const std::vector<DropRoll>& itens, const Vec3& pos, EntityId dono);
    int coletarDoChao(uint32_t id, std::vector<fe::LinhaSaque>& linhas);  // quanto coube; 0 = mochila cheia
    void drawGroundLoot();     // [chao] itens no chão (modelo ou cristal, brilho da raridade)
    void placeColetaveis();  // [coletaveis] GameColetaveis.cpp
    void drawFeixeColetavel(const GroundItem& g, Color cor) const;
    // [mobs] fim
    // [arcano]
    void initArcano();
    void updateArcano(float dt);
    void writeBench() const;
    // [arcano] fim
    // [montarias] (GameMontarias.cpp)
    void updateMontarias(float dt, bool controla, MoveInput* in);
    void drawMounted(const Entity& e);
    void drawMountLineup();
    // [sopro] (GameSopro.cpp) fogo do dragão no clique esquerdo
    void updateSopro(bool controla);
    void fixedSopro(float dt);
    void updateSoproFx(float dt);
    Vec3 miraSopro() const;         // da boca para onde a câmera aponta
    void debugSopro();              // WARLOCK_DEBUG_SOPRO=1: cospe sozinho (prints)
    // [sopro] fim
    // [montarias] fim
    // [inventario] (GameInventory.cpp)
    void newInventory(const std::string& raca);   // kit inicial, já equipado
    void loadInventory(const Json& salvo);         // nulo (save v1) = kit inicial
    void openInventory();
    void updateInventory(float dt);
    void debugWardrobe();  // [roupas] WARLOCK_DEBUG_VITRINE
    void applyEquipment(bool encher = false);      // bônus do equipamento na ficha (encher = vida/energia cheias)
    EquipContext equipContext() const;
    fe::ui::InventoryScreen::Context inventoryContext() const;
    // [glossario] descobertas: itens da mochila/equipados e mobs vistos ou derrotados
    void syncGlossaryInventory();
    void discoverMob(const std::string& id, const Vec3& pos);
    void updateGlossaryDiscovery(float dt);
    // [inventario] fim
    // [comercio] baú e vendedor (GameComercio.cpp)
    void placeChest();                  // collider e posição do mundo atual
    void updateComercio();              // alvo do baú, E e pedido vindo do diálogo
    void openTrade(fe::ui::TradeScreen::Modo modo);
    void updateTrade(float dt);
    void openShop(const std::string& vendedor);
    void openForge();  // [forja] o ferreiro (#182): inventário na aba Receitas, com as receitas dele
    fe::ui::TradeScreen::Context tradeContext() const;
    void resetChest(const Json& salvo);  // novo jogo (nulo) ou save carregado
    // [interiores] prédios com porta (GameInteriores.cpp, #180)
    void placeBuildings();
    const CityDefs& catalogoAtual() const;             // catálogo de modelos do mundo atual
    const InteriorSite* interiorAtual() const;         // nullptr = na rua
    void setInterior(int i);
    void enterInterior(int i, const Vec3& pos, float yaw);
    void leaveInterior();
    void movePlayerThroughDoor(const Vec3& pos, float yaw);
    void updateInteriores();                           // alvo da porta e tecla E
    Vec3 posNoMapa(const Vec3& pos) const;
    void debugInteriores();
    // [missoes] diário, marcador e gatilhos (GameMissoes.cpp)
    void initMissoes();                    // liga o QuestLog ao inventário, às flags e ao nível
    void resetMissoes(const Json& salvo);  // novo jogo (nulo) ou save carregado
    void updateMissoes(float dt);          // varredura, avisos e recompensas
    void openDiario();
    void updateDiario(float dt);
    fe::ui::QuestHud::Info missoesHudInfo() const;
    fe::ui::QuestScreen::Context diarioContext() const;
    std::string nomeNpc(const std::string& id) const;
    std::string nomeDistrito(const std::string& id) const;
    bool portalPerto(const std::string& distrito, float raio) const;
    bool objectivePoint(Vec3& out) const;  // onde fica o objetivo da missão acompanhada (minimapa)
    // [missoes] fim
    // [campanha] atos da história (GameCampanha.cpp)
    void initCampanha(std::vector<std::string>& erros);  // liga às missões e flags; confere as flags de avanço
    void resetCampanha(const Json& salvo);  // novo jogo (nulo) ou save carregado
    void updateCampanha(float dt);          // avanço de ato e faixa
    void updatePrologue(float dt);          // páginas antes do Ato I
    bool campaignBannerVisible() const;
    // [finais] epílogo, créditos e tela final (GameFinais.cpp, #89)
    void startEndingIfDecided();
    void updateEpilogue(float dt);
    // Prólogo ou epílogo na tela: o mundo fica parado e o jogador não controla nada.
    bool historiaNaTela() const { return prologo_.active() || epilogo_.active(); }
    std::vector<std::pair<std::string, bool>> endingList(const std::set<std::string>& vistos) const;
    // [areas] áreas restritas e reputação (GameAreas.cpp)
    void placeAreas();
    void updateAreas(float dt);
    void drawAreas() const;
    const AreaSite* areaSite(const std::string& id) const;
    bool insideArea(const std::string& id) const;
    void notifyReputation();
    // [campanha] fim
    // [chefe] câmara fechada e chefe em fases (GameChefe.cpp, #88)
    void updateChefe(float dt);              // passo fixo, depois da física
    void enterArena(const BossDef& def);     // autosave e descida
    void leaveArena();                       // devolve o jogador à cidade
    void forgetArena();                      // o mundo foi refeito: só zera o estado
    void resetFight(float espera);           // morte: chefe volta inteiro depois de `espera`
    void removeBossEntity(EntityId id);
    void drawArena() const;
    void drawBossHud() const;
    // [chefe] fim
    // [progressao] nível e XP (GameProgressao.cpp)
public:
    // Soma XP ao jogador (abate, missão, descoberta...) e avisa na tela.
    // Combate/mobs: grantXp(data_.progressao.xpAbate(nivelMob, nivelJogador), "Nome do mob").
    void grantXp(int64_t xp, const std::string& motivo);
private:
    void resetProgressao(const std::vector<std::string>& descobertas);
    void updateProgressao(float dt);
    fe::ui::XpHud::Info xpHudInfo() const;
    fe::ui::CharacterSheet::Info fichaInfo() const;
    // [habilidades] tela de equipar (tecla K)
    fe::ui::AbilityScreen::Info habilidadesInfo() const;
    void updateHabilidades(float dt);
    bool telaPersonagemAberta() const { return ficha_.isOpen() || habilidadesUi_.isOpen(); }
    // [progressao] fim

    std::string assetsDir_;
    Font uiFont_{};
    bool ownsFont_ = false;
    double accumulator_ = 0.0;
    float elapsed_ = 0.0f;
    bool quit_ = false;

    // [jogabilidade]
    GameData data_;
    World world_;
    fe::CharacterRenderer characters_;
    fe::ThirdPersonCamera camera_;
    fe::PlayerInput playerInput_;
    std::string debugRace_;    // WARLOCK_DEBUG_RACE
    std::string debugClasse_;  // WARLOCK_DEBUG_CLASSE
    std::string debugShot_;    // WARLOCK_DEBUG_SHOT: salva um print e fecha
    int quadros_ = 0;               // WARLOCK_DEBUG_QUADROS (com WARLOCK_DEBUG_SHOT=prefixo)
    int quadro_ = 0;
    float debugShotTime_ = 4.0f;  // WARLOCK_DEBUG_SHOT_TIME (s)
    bool debugWalk_ = false;   // WARLOCK_DEBUG_WALK: anda sozinho (para prints)
    bool debugJump_ = false;

    // [cidade]
    CityLayout city_;
    bool cityBuilt_ = false;
    // [eldoria] segundo mundo, travessia e portais
    RealmTravel realm_;
    EldoriaWorld eldoria_;
    fe::CityRenderer eldoriaRenderer_;
    bool eldoriaBuilt_ = false;
    std::string cenaMundo_;            // mundo cujo ambiente/arcano está carregado
    std::vector<Vec3> portaisPos_;     // portais do mundo atual (centro do anel)
    int alvoPortal_ = -1;              // portal ao alcance do E (-1 = nenhum)
    struct PortalMenuItem {
        std::string destinoId;         // vazio = atravessar para o mundo ligado
        std::string rotulo;
        std::string detalhe;           // custo ou motivo de não poder
        bool ativo = true;
    };
    PortalNetwork portalNet_;          // [portais] todos os portais conhecidos, por mundo
    uint64_t seedCidade_ = 0;          // seed da cidade (o Nexo existe mesmo estando em Eldoria)
    bool portalMenu_ = false;
    int portalSel_ = 0;
    std::string portalOrigem_;
    std::vector<PortalMenuItem> portalItens_;
    ReturnPoint chegadaPendente_;      // onde surgir ao terminar a viagem rápida (valido = usa)
    float somInstavel_ = 0.0f;
    std::string fraseCarregando_;
    float avisoChegada_ = 0.0f;        // s restantes do título de chegada
    fe::Environment env_;
    fe::CityRenderer cityRenderer_;
    fe::InspectCamera inspectCam_;  // depuração: F4 (voo livre) ou WARLOCK_CAM
    Camera3D inspectView_{};
    bool inspecting_ = false;
    bool showColliders_ = false;
    // [npcs]
    NpcDatabase npcDb_;
    DialogueRegistry dialogos_;
    NpcSystem npcs_{1337};
    InteractionSystem interacao_;
    Conversation conversa_;
    std::set<std::string> flags_;  // flags definidas pelos diálogos (vão para o save)
    fe::DialogueUI dialogueUi_;
    fe::NpcOverlay npcOverlay_;
    EntityId alvoInteracao_ = kInvalidEntity;
    GroundLoot chao_;          // [chao] saque caído esperando o E
    DropPity dropPity_;        // [#95] abates sem raro (vai no save em extra["drops"])
    std::set<std::string> coletados_;  // [coletaveis] pontos já pegos (vai no save em extra["coletaveis"])
    bool coletaveisProntos_ = false;   // os do mundo atual já estão no chão
    uint32_t alvoChao_ = 0;    // [chao] item ao alcance do jogador (0 = nenhum)
    float distanciaDesenho_ = 45.0f;  // m: personagens além disso não animam nem desenham
    // [npcs] fim
    // [combate]
    CombatSystem combat_;
    fe::CombatOverlay combatFx_;
    fe::ProjectileFx projeteisFx_;  // [#124]
    AbilitySystem habilidades_;   // [habilidades] habilidades de raça e classe (teclas 1 a 4)
    fe::AbilityFx habilidadeFx_;  // [habilidades] efeitos visuais
    int habilidadePedida_ = -1;   // tecla lida no frame, aplicada no passo fixo
    std::vector<std::string> habilidadesItem_;  // [inventario] consumíveis usados, aplicados no passo fixo
    std::vector<Placement> estacionados_;  // [pilotar] carros parados da cidade (viram veículos)
    TrafficSystem traffic_;            // [veiculos] tráfego ambiente
    // [pilotar] dirigir os veículos do tráfego (F entra/sai)
    RideSeat conduzindo_;              // o que o jogador está pilotando
    uint32_t alvoVeiculo_ = 0;         // veículo ao alcance do F (0 = nenhum)
    RideControl comandoVeiculo_{};     // lido no frame, aplicado no passo fixo
    bool trocaVeiculo_ = false;        // F pedido no frame
    float batidaVeiculo_ = 0.0f;       // m/s perdidos em batidas desde o último som
    float camDistSalva_ = 4.8f, camDistMaxSalva_ = 10.0f;
    fe::TrafficRenderer trafficFx_;    // [veiculos]
    bool golpePedido_ = false;  // clique lido no frame, golpe aplicado no passo fixo
    AttackInput golpeEntrada_ = AttackInput::Leve;  // [golpes] leve (esquerdo) ou forte (direito)
    float golpeBuffer_ = 0.0f;                      // [golpes] s que o clique antecipado ainda vale
    // [combate] fim
    // [montarias]
    fe::MountRenderer montariasFx_;
    std::string montariaEscolhida_;  // id em montarias.json (vazio = primeira liberada)
    std::string debugMontaria_;      // WARLOCK_DEBUG_MONTARIA: monta essa ao entrar no jogo
    float debugVoo_ = 0.0f;          // WARLOCK_DEBUG_VOO: altura inicial (m) da voadora
    bool debugMontariaFeita_ = false;
    bool debugLineup_ = false;       // WARLOCK_DEBUG_MONTARIAS: todas lado a lado (prints)
    fe::BreathFx soproFx_;           // [sopro]
    bool soproPedido_ = false;       // clique lido no frame, aplicado no passo fixo
    bool dicaMontaria_ = false;      // já mostrou a dica de teclas
    // [montarias] fim
    // [mobs]
    MobSystem mobs_;
    // [mobs] fim
    // [fauna]
    FaunaSystem fauna_;
    EntityId alvoDoma_ = kInvalidEntity;  // domável ao alcance (prompt do E)
    bool domaFx_ = false;                 // círculo de runas aceso durante a doma
    std::set<std::string> luasAvisadas_;
    // [fauna] fim
    // [fendas]
    RiftSystem rift_;
    fe::ui::RiftHud riftHud_;
    bool riftSitesProntos_ = false;         // os portais (estado da #46) já alimentaram o RiftSystem
    struct RiftLook {                       // aparência original do portal enquanto a fenda o tinge
        int portal = -1;
        Rgb corA, corB;
        float instavel = 0.0f;
    };
    std::vector<RiftLook> riftLooks_;
    float riftBlend_ = 0.0f;                // 0..1: o céu e o portal reagem enquanto a fenda está aberta
    Color riftCor_{170, 110, 255, 255};
    float riftFaixaT_ = -1.0f;              // tempo da faixa de aviso (<0 = nenhuma)
    std::string riftFaixaTitulo_, riftFaixaDetalhe_;
    Color riftFaixaCor_{170, 110, 255, 255};
    // [fendas] fim
    // [arcano]
    ArcanoDefs arcanoDefs_;
    fe::ArcanoRenderer arcano_;
    std::vector<fe::ArcanoRenderer::AuraSource> auraBuf_;
    bool conversaArcana_ = false;   // houve círculo de runas para a conversa atual
    bool bench_ = false;            // WARLOCK_DEBUG_BENCH: sem vsync, mede o tempo de frame
    double benchSoma_ = 0.0;
    double benchMax_ = 0.0;
    int benchFrames_ = 0;
    // [arcano] fim
    // [inventario]
    Inventory inventario_;
    fe::ui::InventoryScreen inventarioUi_;
    mutable fe::ui::CharacterPreview previaPersonagem_;  // [roupas] personagem vestido no inventário
    mutable fe::ui::ItemIcons itemIcons_;  // [inventario] miniaturas 3D (cache na GPU)
    // [inventario] fim
    // [comercio]
    Inventory bau_;
    ShopSpots comercio_{};
    bool temComercio_ = false;   // o mundo atual tem baú e vendedor
    bool bauAoAlcance_ = false;
    bool negociando_ = false;    // tela do baú ou da loja aberta
    bool forjando_ = false;      // [forja] o inventário aberto é o do ferreiro
    const ShopDef* loja_ = nullptr;  // a loja aberta (aponta para data_.lojas)
    std::string vendedor_;           // com quem foi a última conversa
    fe::ui::TradeScreen tradeUi_;
    fe::ChestRenderer bauFx_;
    // [interiores]
    std::vector<InteriorSite> predios_;  // do mundo atual
    fe::InteriorRenderer interioresFx_;
    int interior_ = -1;          // sala onde o jogador está (-1 = na rua)
    int portaAlvo_ = -1;
    bool alvoPorta_ = false;     // porta ao alcance do E (de portaAlvo_ ou a de saída)
    // [missoes]
    QuestLog missoes_;
    fe::ui::QuestHud missoesHud_;
    fe::ui::QuestScreen diario_;
    bool diarioAberto_ = false;
    float missoesVarredura_ = 0.0f;
    // [missoes] fim
    // [campanha]
    Campaign campanha_;
    Reputation reputacao_;               // do jogador com cada facção
    std::vector<AreaSite> areaSites_;    // áreas do mundo atual
    bool areasProntas_ = false;
    float areaEsbarrao_ = 0.0f;          // s até poder avisar de novo que a barreira está fechada
    fe::ui::AtoBanner atoBanner_;
    fe::ui::Prologo prologo_;
    fe::ui::Epilogo epilogo_;  // [finais]
    // [campanha] fim
    // [chefe]
    const BossDef* arena_ = nullptr;     // nullptr = fora da câmara
    BossFight luta_;
    EntityId chefeId_ = kInvalidEntity;
    EntityId sentinelaId_ = kInvalidEntity;
    std::vector<EntityId> reforcos_;
    Vec3 voltaPos_;                      // onde o jogador estava antes de descer (e o que o save grava)
    bool despertado_ = false;
    float chefeEspera_ = 0.0f;           // s até o chefe (re)aparecer
    float saidaEm_ = 0.0f;               // s até subir, depois da vitória
    float impactoT_ = 0.0f;              // clarão do último golpe
    BossStrike impacto_;
    // [chefe] fim
    // [glossario]
    Glossary glossario_;
    fe::ui::GlossaryScreen glossarioUi_;
    bool glossarioAberto_ = false;
    float glossarioVarredura_ = 0.0f;
    // [glossario] fim
    // [progressao]
    fe::ui::XpHud xpHud_;
    fe::ui::CharacterSheet ficha_;
    fe::ui::AbilityScreen habilidadesUi_;  // [habilidades]
    std::set<std::string> descobertas_;  // distritos que já deram XP (vão para o save)
    bool debugXpFeito_ = false;
    // [progressao] fim

    // [interface]
    ScreenFlow flow_;
    GameSettings settings_;
    std::string dataDir_;       // %APPDATA%/WarlockIron (ou saves/ ao lado do exe)
    std::string savePath_;      // save do personagem em jogo
    std::vector<std::string> saves_;  // saves legíveis, na ordem do menu
    std::string configPath_;
    fe::ui::Fonts fonts_;
    fe::ui::UiSounds sons_;
    fe::ui::MainMenu mainMenu_;
    fe::ui::OptionsMenu options_;
    fe::ui::CharacterCreation creation_;
    fe::ui::PauseMenu pause_;
    fe::ui::Hud hud_;
    fe::ui::MapScreen mapaUi_;  // [mapa]
    std::map<std::string, Vec3> destinos_;  // [rota] por mundo (vai no save em extra["destinos"])
    RouteGrid grade_;                       // [rota] montada no primeiro uso em cada mundo
    std::vector<Vec3> rota_;
    Vec3 rotaDe_;
    double rotaEm_ = 0.0;
    fe::ui::ScreenBlur blur_;
    Camera3D menuCam_{};
    float menuOrbit_ = 0.0f;
    float fade_ = 1.0f;          // preto que some ao trocar de tela
    int flowChanges_ = 0;
    Screen ultimaBase_ = Screen::MenuPrincipal;
    std::string distritoAtual_;
    std::string ultimaRaca_ = "humano";
    std::string debugScreen_;    // WARLOCK_DEBUG_SCREEN: menu, criacao, jogo, pausa, opcoes
    bool debugScreenDone_ = false;
    // [interface] fim
    // [audio]
    fe::AudioSystem audio_;
    float passoDist_ = 0.9f;   // metros desde o último passo
    float tempoNoAr_ = 0.0f;
    bool conversaSom_ = false;
    std::string armaSom_;      // arma do jogador no último quadro (som de equipar)
    bool armaSomValida_ = false;
    // [audio] fim
};

} // namespace warlock
