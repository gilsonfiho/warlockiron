#pragma once

#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include "entity/Entity.hpp"
#include "mob/Mob.hpp"
#include "race/Race.hpp"
#include "character/DerivedClips.hpp"
#include "combat/CombatDefs.hpp"
#include "raylib.h"

namespace warlock::fe {

// [pilotar] Lugar de quem pilota um veículo aberto, em metros a partir da origem
// do veículo: x para a esquerda, y para cima, z para a frente. Mãos e pés são espelhados.
struct RiderSeat {
    Vector3 assento{0.0f, 0.8f, 0.0f};
    Vector3 mao{0.3f, 0.8f, 0.4f};
    Vector3 pe{0.2f, 0.35f, 0.0f};
    float tronco = 0.0f;  // rad para a frente
    float teto = 0.0f;    // [motorista] topo da cabeça (0 = senta em assento.y)
    bool carro = false;   // [motorista] mãos no volante e tronco no encosto, não pose de moto
};

// Desenha os personagens: um modelo .glb por raça (mapeado em racas.json),
// altura normalizada por corpo.altura, tinta por raça, animação
// parado/andar/correr/pular com transição suave e velocidade proporcional ao
// deslocamento. O estado de animação fica guardado por EntityId.
// Uma entidade com Entity::modelo usa esse .glb no lugar do modelo da raça
// (carregado sob demanda, uma vez, com as animações UAL e a altura da raça).
// Sem o .glb, desenha um corpo procedural com as proporções da raça.
class CharacterRenderer {
public:
    CharacterRenderer() = default;
    ~CharacterRenderer();
    CharacterRenderer(const CharacterRenderer&) = delete;
    CharacterRenderer& operator=(const CharacterRenderer&) = delete;

    void load(const std::string& assetsDir, const RaceRegistry& races);  // carrega um modelo por raça
    void unload();
    Shader shader() const { return sceneShader_; }
    void setShader(Shader shader);           // aplica a todos os materiais (iluminação da cidade)
    void update(const Entity& e, float dt);  // avança a animação da entidade (estado guardado por EntityId)
    void draw(const Entity& e) const;        // desenha na pose atual
    // [montarias] Altura do quadril (m, acima dos pés) na pose sentada da raça.
    float mountedHipHeight(const Entity& e) const;
    // [pilotar] Desenha a entidade sentada no veículo em `pos` (rumo e.yaw), com as
    // mãos no guidão e os pés nos pedais. Não guarda estado: vale para o jogador e
    // para os pilotos do tráfego (CharacterRider.cpp).
    void drawRider(const Entity& e, const RiderSeat& lugar, Vector3 pos, float tempo) const;
    void drawPreview(const std::string& racaId, Vector3 pos, float yaw, float time,
                     const Outfit* vestes = nullptr, bool correndo = false) const;  // tela de criação e inventário
    // [roupas] Meia largura (m) dos corpos que são mais largos que altos (robô); 0 para os de pé, em pose.
    float previewHalfWidth(const std::string& racaId) const;

    // [mobs] Mob com Entity::mobId usa o visual de mobs.json (modelo, animações,
    // escala e tinta) sobre a raça base.
    void setMobs(const MobDatabase* mobs) { mobs_ = mobs; }

    // [chao] Arma deitada no chão (mesmo modelo da mão), centrada em `pos`.
    // `arco`/`cor`: corda do arco, que não faz parte do modelo (#124).
    void drawProp(const std::string& modelo, Vector3 pos, float yaw, const BowShape& arco = {}, Color cor = WHITE);

    // Extras opcionais.
    void forget(EntityId id) {  // entidade removida do mundo
        states_.erase(id);
        rastros_.erase(id);
    }
    bool loaded() const { return loaded_; }

private:
    // [golpes] Atacar2: segundo soco do combo (cruzado, ou jab se o atacar já for o cruzado).
    // [armas] ArmaGolpe: clipe de golpe da arma empunhada (Entity::empunhada.golpe).
    enum class Clip { Parado, Andar, Correr, PularInicio, Pular, Atacar, Dano, Morrer, Atacar2, ArmaGolpe, Montado, Pastar, Agachado, AgachadoAndar, Count };

    // [armas] Ossos de uma mão (pegada da arma) e do braço (postura sobreposta).
    struct HandRig {
        int mao = -1;
        int indicador = -1;
        int minimo = -1;  // mínimo (ou anelar, se o esqueleto não tiver)
        int medio = -1;
        int clavicula = -1;  // pai do braço: a postura entra a partir daqui
        int braco = -1;      // raiz da subárvore trocada pela postura
        bool ok() const { return mao >= 0 && indicador >= 0 && minimo >= 0 && medio >= 0; }
        bool bracoOk() const { return clavicula >= 0 && braco >= 0; }
    };

    // [armas] Modelo de arma (.glb), carregado uma vez por caminho.
    struct WeaponAsset {
        std::string path;
        Model model{};
        BoundingBox caixa{};
    };

    // [golpes] Ossos da perna direita para o chute procedural (os .glb não têm
    // clipe de chute): -1 = o esqueleto não tem perna (robô quadrúpede etc.).
    struct LegRig {
        int coxa = -1;
        int canela = -1;
        int pe = -1;
        int coxaE = -1;   // perna esquerda (voadora: encolhe)
        int canelaE = -1;
        int peE = -1;
        int tronco = -1;  // primeiro osso da coluna (inclina para equilibrar)
        int bacia = -1;   // pelve: bascula para trás e alivia a flexão do quadril
        int pescoco = -1;  // [pilotar] ergue a cabeça de quem pilota inclinado
        Vector3 frente{0.0f, 0.0f, 1.0f};  // frente do modelo (do pé para a ponta), espaço do modelo
        Vector3 lado{-1.0f, 0.0f, 0.0f};   // do quadril esquerdo para o direito
        bool ok() const { return coxa >= 0 && canela >= 0 && pe >= 0; }
        bool esquerdaOk() const { return coxaE >= 0 && canelaE >= 0 && peE >= 0; }
    };

    // [roupas] Camada de roupa/armadura: triângulos do corpo na região dos ossos
    // de um slot (cabeça, torso, pernas, mãos, pés), afastados pela normal a cada quadro e
    // pintados com a cor do item (faixas neon nas bordas). Serve para qualquer
    // modelo, sem malha própria por item.
    struct ShellPart {
        int mesh = -1;
        std::vector<int> origem;  // vértice do corpo para cada vértice da camada
        Mesh malha{};
    };
    struct OutfitShell {
        bool pronto = false;
        float afasta = 0.0f;  // afastamento pela normal, em unidades da malha
        std::vector<ShellPart> partes;
    };
    static constexpr int kRegioesRoupa = 6;  // 0 = cabeça, 1 = torso, 2 = pernas, 3 = mãos, 4 = pés, 5 = costas

    struct OutfitModel;
    struct ModelAsset {
        std::string path;
        Model model{};
        ModelAnimation* anims = nullptr;
        int animCount = 0;
        std::vector<Shader> originalShaders;
        LegRig perna;  // [golpes]
        HandRig maos[2];  // [armas] 0 = direita, 1 = esquerda
        bool esqueletoUal = false;  // [roupas] corpo de pele (humano e afins), não de lataria
        mutable std::vector<const OutfitModel*> sombreadas;  // [roupas] peças que escureceram a pele por último
        mutable OutfitShell vestes[kRegioesRoupa];  // [roupas] montadas na primeira vez que são vestidas
    };

    struct RaceVisualState {
        std::string id;
        RaceDef def;  // cópia: usada para normalizar variantes de modelo
        int asset = -1;  // índice em assets_, -1 = procedural
        int clips[static_cast<int>(Clip::Count)] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
        float escalaY = 1.0f;
        float escalaXZ = 1.0f;
        float offsetY = 0.0f;  // eleva o modelo para os pés ficarem em y = 0
        Color tinta = WHITE;
        Color cor = GRAY;
        bool holografico = false;
        BodyProportions corpo;
    };

    // [#124] Pose do tiro com arco: tronco de lado, um braço estende o arco, o outro puxa a corda.
    struct BowAim {
        float peso = 0.0f;     // 0 = pose normal, 1 = mirando
        float puxada = 0.0f;   // mão da corda: 0 = corda em repouso, 1 = junto ao queixo
        bool flecha = false;   // flecha encaixada (até soltar)
    };

    struct AnimState {
        std::string racaId;
        Clip clip = Clip::Parado;
        float time = 0.0f;
        Clip prevClip = Clip::Parado;
        float prevTime = 0.0f;
        float blend = 1.0f;  // 0 = só o clipe anterior, 1 = só o atual
        float fade = 0.18f;  // duração da transição atual, s
        bool noAr = false;
        float agacha = 0.0f;  // [#168] 0 de pé .. 1 agachado (suavizado)
        // [combate] últimos contadores vistos (Entity::combate): golpe e dano tocam uma vez.
        bool combateIniciado = false;
        uint32_t golpesVistos = 0;
        uint32_t danosVistos = 0;
        // [golpes] chute procedural em andamento (0 = nenhum; 1 chute, 2 giratório, 3 voadora)
        uint8_t chute = 0;
        float chuteT = 0.0f;
        float ritmoChute = 1.0f;   // [#60] velocidade do chute (cabe na recarga do golpe)
        float ritmoGolpe = 1.35f;  // [#60] velocidade do clipe do soco em curso
        // [armas] arma empunhada: clipes resolvidos no .glb do personagem e o modelo
        std::string armaItem;      // item visto da última vez (troca = resolve de novo)
        int armaPostura = -1;      // clipe da postura (só o braço da arma)
        int armaGolpe = -1;        // clipe do golpe com a arma
        int armaModelo = -1;       // índice em weapons_
        int armaMao = 0;           // 0 = direita, 1 = esquerda
        uint8_t golpeArma = 0;     // StrikeAnim do golpe de arma em curso
        float ritmoArma = 1.35f;   // velocidade do clipe desse golpe
        float armaT = 0.0f;        // tempo da postura (laço)
        BowAim arco;               // [#124] tiro com arco em curso
        float desdeSolta = 9.0f;   // s desde que a corda foi solta
        uint32_t disparosVistos = 0;
    };

    struct RiderPose;  // [pilotar]
    // Pose de amostragem: clipe + tempo, misturada com a anterior.
    struct PoseRequest {
        int animA = -1;
        float timeA = 0.0f;
        bool loopA = true;
        int animB = -1;
        float timeB = 0.0f;
        bool loopB = true;
        float blend = 1.0f;  // peso de A
        uint8_t chute = 0;   // [golpes] chute procedural por cima da pose
        float chuteT = 0.0f;
        int postura = -1;          // [armas] clipe sobreposto no braço da arma
        float posturaT = 0.0f;
        float posturaPeso = 0.0f;  // 0 = sem postura, 1 = braço todo da postura
        int mao = 0;
        float montado = 0.0f;      // [montarias] peso das pernas abertas na sela
        const RiderPose* piloto = nullptr;  // [pilotar] corpo encaixado no veículo
        float agacha = 0.0f;                // [#168] agachado por cima de um clipe de pé
        BowAim arco;                        // [#124]
    };

    // [pilotar] RiderSeat já no espaço do modelo.
    struct RiderPose {
        bool carro = false;
        Vector3 bacia;
        Vector3 maos[2];  // 0 = direita, 1 = esquerda
        Vector3 pes[2];
        float tronco = 0.0f;
        float metro = 1.0f;  // unidades do modelo por metro
    };

    // [armas] Rastro da lâmina: pares base/ponta em coordenadas do mundo.
    struct TrailPoint {
        Vector3 base;
        Vector3 ponta;
        float t = 0.0f;
    };

    const RaceVisualState* findRace(const std::string& id) const;
    const RaceVisualState* visualFor(const Entity& e) const;  // raça ou variante por modelo
    void ensureVariant(const Entity& e);
    void ensureMobVariant(const Entity& e, const MobDef& m);
    int loadAsset(const std::string& path);                   // índice em assets_ ou -1
    void resolveClips(RaceVisualState& r, const RaceAnimNames& n) const;
    int resolveClip(const RaceVisualState& r, Clip c) const;
    bool clipLoops(Clip c) const {
        return c != Clip::PularInicio && c != Clip::Pular && c != Clip::Atacar && c != Clip::Dano &&
               c != Clip::Morrer && c != Clip::Atacar2;
    }
    float clipDuration(const RaceVisualState& r, Clip c) const;
    PoseRequest makePose(const RaceVisualState& r, const AnimState& s) const;
    void applyPose(const ModelAsset& a, const PoseRequest& p) const;
    void samplePose(const ModelAnimation& anim, float time, bool loop, std::vector<Transform>& out) const;
    void applyKick(const ModelAsset& a, const PoseRequest& p) const;
    void applyStraddle(const ModelAsset& a, float peso) const;  // [montarias] pernas na sela  // [golpes] perna sobre poseA_
    void applyCrouch(const ModelAsset& a, float peso) const;     // [#168] CharacterCrouch.cpp
    void applyRider(const ModelAsset& a, const RiderPose& p) const;  // [pilotar] sobre poseA_
    float giroChute(const RaceVisualState& r, const AnimState& s) const;  // [golpes] rad extras de yaw
    // [armas]
    int clipIndex(const RaceVisualState& r, const AnimState& s, Clip c) const;
    float clipLength(const RaceVisualState& r, const AnimState& s, Clip c) const;
    void ensureWeapon(const Entity& e, const RaceVisualState& r, AnimState& s);
    int loadWeapon(const std::string& path);
    void applyPosture(const ModelAsset& a, const PoseRequest& p) const;
    Matrix bodyTransform(const RaceVisualState& r, const ModelAsset& a, Vector3 pos, float yaw) const;
    // [#124] tiro com arco (CharacterBow.cpp)
    void updateBow(const Entity& e, AnimState& s, float dt) const;
    void applyBow(const ModelAsset& a, const BowAim& arco, int mao) const;  // sobre poseA_
    void drawBowString(const ModelAsset& a, const Entity& e, const AnimState& s, const Matrix& corpo, Vector3 centro,
                       Vector3 X, Vector3 Y, Vector3 Z, float k) const;
    void drawWeapon(const Entity& e, const RaceVisualState& r, const AnimState& s, Vector3 pos, float yaw) const;
    void skin(const ModelAsset& a) const;
    void skinModel(const Model& model, const std::vector<Matrix>& bones) const;  // [roupas]
    void drawModel(const RaceVisualState& r, const PoseRequest& pose, Vector3 pos, float yaw,
                   const Outfit* vestes = nullptr) const;
    // [roupas] Peça com modelo 3D próprio (models/outfits/<item>/<raça>.glb)
    struct OutfitModel {
        bool tentou = false;
        bool ok = false;
        Model model{};
        std::vector<int> mapa;  // osso da peça -> osso do corpo (por nome)
        std::vector<Shader> originais;
        std::vector<std::vector<float>> recolhe;  // [roupas] por malha do corpo: recuo da pele coberta (unid. da malha)
        std::vector<std::vector<float>> sombra;   // [roupas] idem: 0..1, pele de perna e pé escondida pela peça
    };
    const OutfitModel* outfitModel(const std::string& item, const std::string& raca, const ModelAsset& corpo,
                                   const std::array<uint8_t, 3>* tinta = nullptr) const;
    bool drawOutfitModel(const RaceVisualState& r, const ModelAsset& corpo, const WornPiece& peca,
                         const Matrix& transform) const;
    void buildShell(const ModelAsset& a, int regiao) const;  // [roupas]
    void sombreiaPeleCoberta(const ModelAsset& a, const std::vector<const OutfitModel*>& pecas) const;
    void measureCoverage(const Model& corpo, OutfitModel& om) const;
    void afundaCorpoSobRoupa(const RaceVisualState& r, const ModelAsset& a, const Outfit& o) const;
    void drawOutfit(const RaceVisualState& r, const ModelAsset& a, const Outfit& o, const Matrix& transform) const;
    void drawProcedural(const RaceVisualState& r, Vector3 pos, float yaw, float walkPhase,
                        float swing) const;
    void computeNormalization(RaceVisualState& r, const RaceDef& def) const;

    std::vector<ModelAsset> assets_;
    std::vector<WeaponAsset> weapons_;  // [armas]
    mutable std::unordered_map<EntityId, std::deque<TrailPoint>> rastros_;  // [armas]
    std::vector<RaceVisualState> races_;
    std::unordered_map<std::string, RaceVisualState> variants_;  // "raca|modelo"
    std::string assetsDir_;
    std::vector<ClipRecipe> clipRecipes_;  // [#94]
    bool clipRecipesLoaded_ = false;
    const MobDatabase* mobs_ = nullptr;
    std::unordered_map<EntityId, AnimState> states_;
    Shader sceneShader_{};
    bool hasSceneShader_ = false;
    mutable std::map<std::string, float> quadrilMontado_;  // [montarias] cache por visual
    Shader holoShader_{};
    int holoTimeLoc_ = -1;
    bool loaded_ = false;

    mutable std::unordered_map<std::string, OutfitModel> pecas3d_;  // [roupas] "item|raça"
    mutable std::vector<Matrix> ossosPeca_;
    mutable Material roupaMat_{};  // [roupas] material das camadas (sem textura)
    mutable Shader roupaShaderPadrao_{};
    mutable bool roupaMatOk_ = false;

    mutable std::vector<Transform> poseA_;
    mutable std::vector<Transform> poseB_;
    mutable std::vector<Transform> poseC_;  // [armas] postura da arma
    mutable std::vector<Matrix> boneMatrices_;
};

} // namespace warlock::fe
