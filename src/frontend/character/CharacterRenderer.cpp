#include <cstring>
#include "character/CharacterRenderer.hpp"

#include <algorithm>
#include <cfloat>
#include <cctype>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <initializer_list>

#include "character/DerivedClips.hpp"
#include "character/OutfitTint.hpp"
#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

// Igual ao MAX_MATERIAL_MAPS interno da raylib (config.h).
constexpr int kMaxMaterialMaps = 12;

// A raylib amostra as animações glTF a cada 17 ms.
constexpr float kFrameTime = 0.017f;
constexpr float kFadeChao = 0.18f;
constexpr float kFadeAr = 0.10f;
constexpr float kFadeAterrissar = 0.12f;
constexpr float kParadoLimite = 0.2f;  // m/s abaixo disso conta como parado
constexpr float kRitmoAcao = 1.35f;    // [combate] golpe e reação tocam um pouco mais rápido
constexpr float kChuteDur = 0.55f;     // [golpes] s do chute procedural
constexpr float kVoadoraDur = 0.65f;
constexpr float kGiratorioDur = 0.7f;
// [#60] O golpe tem que acabar junto com a recarga: se o clipe é mais longo que
// ela, toca mais rápido (até kRitmoMax) para ocupar só kEncaixe da recarga.
constexpr float kEncaixe = 0.9f;
constexpr float kRitmoMax = 3.0f;
constexpr float kRastroVida = 0.16f;   // [armas] s que o rastro da lâmina dura
constexpr float kTracoVida = 0.14f;    // [armas] s do traço do disparo

float smooth01(float a, float b, float x) {
    const float t = clampf((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// [golpes] Osso pelo nome, ignorando maiúsculas: algum dos `nomes`, do lado direito.
int findBone(const Model& m, std::initializer_list<const char*> nomes) {
    for (int b = 0; b < m.boneCount; ++b) {
        std::string n = m.bones[b].name;
        for (char& ch : n) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* alvo : nomes) {
            if (n == alvo) return b;
        }
    }
    return -1;
}

// Shader holográfico: ciano translúcido, scanlines, borda (fresnel) e leve
// cintilação. Desenhado com blending aditivo e sem escrever no depth buffer.
const char* kHoloVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
out vec3 fragPos;
out vec3 fragNormal;
out vec2 fragTexCoord;
out vec3 camPos;
void main() {
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragTexCoord = vertexTexCoord;
    camPos = -(transpose(mat3(matView)) * matView[3].xyz);
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kHoloFs = R"(#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec2 fragTexCoord;
in vec3 camPos;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float time;
out vec4 finalColor;
void main() {
    vec3 n = normalize(fragNormal);
    vec3 v = normalize(camPos - fragPos);
    float fres = pow(1.0 - clamp(abs(dot(n, v)), 0.0, 1.0), 2.0);
    float scan = 0.6 + 0.4 * sin(fragPos.y * 120.0 - time * 8.0);
    float band = smoothstep(0.92, 1.0, fract(fragPos.y * 0.5 - time * 0.35));
    float flicker = 0.88 + 0.12 * sin(time * 31.0) * sin(time * 7.3 + 1.7);
    float lum = dot(texture(texture0, fragTexCoord).rgb, vec3(0.3, 0.59, 0.11));
    vec3 cyan = vec3(0.20, 0.80, 1.00);
    float a = (0.35 + 1.1 * fres + 0.35 * lum) * scan * flicker + band * 0.7;
    finalColor = vec4(cyan * a * colDiffuse.rgb, 1.0);
}
)";

// [roupas] Região do corpo de um osso, na ordem de drawOutfit: 0 = cabeça, 1 = torso (com os
// braços, como uma jaqueta), 2 = pernas (da bacia às canelas), 3 = mãos, 4 = pés, -1 = fora (raiz).
// Vale para o esqueleto UAL, o do androide e o do robô quadrúpede.
int boneRegion(const char* nome) {
    std::string n = nome ? nome : "";
    for (char& ch : n) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    auto tem = [&](const char* s) { return n.find(s) != std::string::npos; };
    if (n.rfind("head", 0) == 0 || n.rfind("neck", 0) == 0) return 0;
    if (tem("hand") || tem("palm") || tem("thumb") || tem("index") || tem("middle") || tem("pinky") || n.rfind("ring", 0) == 0 ||
        n.rfind("gun", 0) == 0) {
        return 3;
    }
    if (tem("foot") || tem("ball") || tem("leg3")) return 4;
    if (n == "pelvis" || n == "hips" || tem("thigh") || tem("calf") || tem("leg")) return 2;
    if (tem("spine") || tem("clavicle") || tem("upperarm") || tem("lowerarm") || tem("shoulder") || n == "abdomen" ||
        n == "torso" || n == "body") {
        return 1;
    }
    return -1;
}

Color toColor(const std::array<uint8_t, 3>& c) { return Color{c[0], c[1], c[2], 255}; }

Color withAlphaF(Color c, float a) {
    c.a = static_cast<unsigned char>(clampf(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

Transform lerpTransform(const Transform& a, const Transform& b, float t) {
    Transform r;
    r.translation = Vector3Lerp(a.translation, b.translation, t);
    r.rotation = QuaternionSlerp(a.rotation, b.rotation, t);
    r.scale = Vector3Lerp(a.scale, b.scale, t);
    return r;
}

// Ponto local (x para a esquerda do personagem, y para cima, z para frente)
// girado pelo yaw e somado à posição.
Vector3 localToWorld(Vector3 pos, float yaw, Vector3 p) {
    const float s = std::sin(yaw);
    const float c = std::cos(yaw);
    return Vector3{pos.x + p.x * c + p.z * s, pos.y + p.y, pos.z - p.x * s + p.z * c};
}

} // namespace

CharacterRenderer::~CharacterRenderer() { unload(); }

void CharacterRenderer::load(const std::string& assetsDir, const RaceRegistry& races) {
    unload();
    assetsDir_ = assetsDir;

    holoShader_ = LoadShaderFromMemory(kHoloVs, kHoloFs);
    holoTimeLoc_ = GetShaderLocation(holoShader_, "time");

    for (const RaceDef& def : races.all()) {
        RaceVisualState r;
        r.id = def.id;
        r.def = def;
        r.corpo = def.corpo;
        r.cor = toColor(def.cor);
        r.tinta = def.visual.temTinta ? toColor(def.visual.tinta) : WHITE;
        r.holografico = def.visual.holografico;

        if (!def.modelo.empty()) r.asset = loadAsset(assetsDir_ + "/" + def.modelo);
        if (r.asset >= 0) resolveClips(r, def.visual.anim);
        computeNormalization(r, def);
        TraceLog(LOG_INFO, "CHAR: %s modelo=%d escala=%.3f largura=%.3f clipes=%d,%d,%d,%d,%d montado=%d", r.id.c_str(),
                 r.asset, r.escalaY, r.escalaXZ, r.clips[0], r.clips[1], r.clips[2], r.clips[3], r.clips[4], r.clips[static_cast<int>(Clip::Montado)]);
        races_.push_back(std::move(r));
    }
    loaded_ = true;
}

int CharacterRenderer::loadAsset(const std::string& path) {
    auto it = std::find_if(assets_.begin(), assets_.end(),
                           [&](const ModelAsset& a) { return a.path == path; });
    if (it != assets_.end()) return static_cast<int>(it - assets_.begin());
    if (!FileExists(path.c_str())) return -1;
    ModelAsset a;
    a.path = path;
    a.model = LoadModel(path.c_str());
    if (a.model.meshCount <= 0) {
        UnloadModel(a.model);
        return -1;
    }
    // A raylib grava COLOR_1 por cima de COLOR_0. Peças criadas por script (cabelo,
    // orelhas, barba, acessórios) podem trazer cor (0,0,0,0) ali, e o shader da
    // cidade recorta alfa < 0.5: essas peças sumiam no jogo. Vértice transparente
    // vira branco opaco (não tinge a textura).
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        Mesh& mesh = a.model.meshes[mi];
        if (!mesh.colors) continue;
        bool mudou = false;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            unsigned char* c = mesh.colors + v * 4;
            if (c[3] < 128) {
                c[0] = c[1] = c[2] = c[3] = 255;
                mudou = true;
            }
        }
        if (mudou && mesh.vboId && mesh.vboId[3] > 0) {
            rlUpdateVertexBuffer(mesh.vboId[3], mesh.colors, mesh.vertexCount * 4, 0);
        }
    }
    a.anims = LoadModelAnimations(path.c_str(), &a.animCount);
    // [#94] clipes de golpe derivados (lança, pesada, adagas, rajada, cajado), de assets/data/animacoes.json
    if (!clipRecipesLoaded_) {
        clipRecipes_ = loadClipRecipes(assetsDir_ + "/data/animacoes.json");
        clipRecipesLoaded_ = true;
    }
    appendDerivedClips(a.anims, a.animCount, a.model, clipRecipes_);
    // [golpes] perna direita para o chute (esqueleto UAL ou o do androide)
    {
        const Model& m = a.model;
        LegRig& l = a.perna;
        l.coxa = findBone(m, {"thigh_r", "upperleg.r", "upperleg_r", "rightupleg"});
        l.canela = findBone(m, {"calf_r", "lowerleg.r", "lowerleg_r", "rightleg"});
        l.pe = findBone(m, {"foot_r", "foot.r", "rightfoot", "lowerleg.r_end"});
        l.coxaE = findBone(m, {"thigh_l", "upperleg.l", "upperleg_l", "leftupleg"});
        l.canelaE = findBone(m, {"calf_l", "lowerleg.l", "lowerleg_l", "leftleg"});
        l.peE = findBone(m, {"foot_l", "foot.l", "leftfoot", "lowerleg.l_end"});
        l.tronco = findBone(m, {"spine_01", "abdomen", "spine"});
        l.bacia = findBone(m, {"pelvis", "hips"});
        l.pescoco = findBone(m, {"neck_01", "neck"});
        const int ponta = findBone(m, {"ball_r", "foot.r_end", "righttoebase"});
        if (l.ok() && m.bindPose && ponta >= 0) {
            Vector3 f = Vector3Subtract(m.bindPose[ponta].translation, m.bindPose[l.pe].translation);
            f.y = 0.0f;
            if (Vector3Length(f) > 1e-4f) l.frente = Vector3Normalize(f);
        }
        if (l.ok() && l.esquerdaOk() && m.bindPose) {
            Vector3 d = Vector3Subtract(m.bindPose[l.coxa].translation, m.bindPose[l.coxaE].translation);
            d = Vector3Subtract(d, Vector3Scale(l.frente, Vector3DotProduct(d, l.frente)));
            d.y = 0.0f;
            if (Vector3Length(d) > 1e-4f) l.lado = Vector3Normalize(d);
        }
    }
    // [armas] mãos (pegada) e braços (postura) do esqueleto UAL ou do androide
    {
        const Model& m = a.model;
        HandRig& d = a.maos[0];
        d.mao = findBone(m, {"hand_r", "palm2.r"});
        d.indicador = findBone(m, {"index_01_r", "index.r"});
        d.minimo = findBone(m, {"pinky_01_r", "ring1.r", "ring_01_r"});
        d.medio = findBone(m, {"middle_01_r", "middle1.r"});
        d.clavicula = findBone(m, {"clavicle_r", "shoulder.r"});
        d.braco = findBone(m, {"upperarm_r", "upperarm.r"});
        HandRig& e = a.maos[1];
        e.mao = findBone(m, {"hand_l", "palm2.l"});
        e.indicador = findBone(m, {"index_01_l", "index.l"});
        e.minimo = findBone(m, {"pinky_01_l", "ring1.l", "ring_01_l"});
        e.medio = findBone(m, {"middle_01_l", "middle1.l"});
        e.clavicula = findBone(m, {"clavicle_l", "shoulder.l"});
        e.braco = findBone(m, {"upperarm_l", "upperarm.l"});
    }
    a.esqueletoUal = findBone(a.model, {"pelvis"}) >= 0 && findBone(a.model, {"spine_01"}) >= 0;  // [roupas]
    for (int i = 0; i < a.model.materialCount; ++i) {
        a.originalShaders.push_back(a.model.materials[i].shader);
        // Personagens são opacos; alguns .glb exportam alpha 0 na cor base.
        a.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color.a = 255;
    }
    assets_.push_back(std::move(a));
    return static_cast<int>(assets_.size()) - 1;
}

void CharacterRenderer::resolveClips(RaceVisualState& r, const RaceAnimNames& n) const {
    const ModelAsset& a = assets_[static_cast<size_t>(r.asset)];
    // [golpes] segundo soco do combo: o cruzado (ou o jab, se o atacar da raça já é o cruzado)
    static const std::string kCruzado = "Punch_Cross";
    static const std::string kJab = "Punch_Jab";
    const std::string* segundo = n.atacar == kCruzado ? &kJab : &kCruzado;
    const std::string* nomes[] = {&n.parado, &n.andar, &n.correr, &n.pularInicio, &n.pular,
                                  &n.atacar, &n.dano, &n.morrer, segundo};
    // Só os clipes com nome aqui; os demais (ex.: golpe da arma) são resolvidos à parte.
    constexpr int kNomes = static_cast<int>(sizeof(nomes) / sizeof(nomes[0]));
    for (int c = 0; c < std::min(kNomes, static_cast<int>(Clip::Count)); ++c) {
        if (nomes[c]->empty()) continue;
        for (int i = 0; i < a.animCount; ++i) {
            if (*nomes[c] == a.anims[i].name && a.anims[i].boneCount == a.model.boneCount &&
                a.anims[i].frameCount > 0) {
                r.clips[c] = i;
                break;
            }
        }
    }
    // [#168] clipes de agachar do esqueleto UAL; sem eles (androide, robô), applyCrouch dobra as pernas
    for (const auto& [clip, nome] : {std::pair{Clip::Agachado, "Crouch_Idle_Loop"}, std::pair{Clip::AgachadoAndar, "Crouch_Fwd_Loop"}}) {
        for (int i = 0; i < a.animCount; ++i) {
            if (std::string(a.anims[i].name) == nome && a.anims[i].boneCount == a.model.boneCount && a.anims[i].frameCount > 0) {
                r.clips[static_cast<int>(clip)] = i;
                break;
            }
        }
    }
    // [fauna] cabeça baixa pastando (mobs/fauna com "anim.pastar")
    if (!n.pastar.empty()) {
        for (int i = 0; i < a.animCount; ++i) {
            if (n.pastar == a.anims[i].name && a.anims[i].boneCount == a.model.boneCount && a.anims[i].frameCount > 0) {
                r.clips[static_cast<int>(Clip::Pastar)] = i;
                break;
            }
        }
    }
    // [montarias] pose sentada (Quaternius UAL: Sitting_Idle_Loop; androide: Sitting)
    for (const char* nome : {"Sitting_Idle_Loop", "Sitting", "Sit_Idle", "Sitting_Idle"}) {
        if (r.clips[static_cast<int>(Clip::Montado)] >= 0) break;
        for (int i = 0; i < a.animCount; ++i) {
            if (std::string(a.anims[i].name) == nome && a.anims[i].boneCount == a.model.boneCount &&
                a.anims[i].frameCount > 0) {
                r.clips[static_cast<int>(Clip::Montado)] = i;
                break;
            }
        }
    }
}

// Variante de modelo por entidade (NPC com "modelo" no JSON): mesmo corpo da raça
// (altura, velocidade), mas com o .glb próprio, animações UAL e sem tinta/largura extra.
void CharacterRenderer::ensureVariant(const Entity& e) {
    if (!e.mobId.empty() && mobs_ && loaded_) {
        if (const MobDef* m = mobs_->find(e.mobId)) {
            ensureMobVariant(e, *m);
            return;
        }
    }
    if (e.modelo.empty() || !loaded_) return;
    const std::string key = e.racaId + "|" + e.modelo;
    if (variants_.count(key)) return;
    const RaceVisualState* base = findRace(e.racaId);
    if (!base) return;
    RaceVisualState v = *base;
    v.id = key;
    v.asset = loadAsset(assetsDir_ + "/" + e.modelo);
    for (int& c : v.clips) c = -1;
    v.def.corpo.largura = 1.0f;
    v.def.visual.escala = 1.0f;
    v.def.visual.largura = 1.0f;
    v.def.visual.temTinta = false;
    v.tinta = WHITE;
    if (v.asset >= 0) {
        RaceAnimNames ual;
        ual.parado = "Idle_Loop";
        ual.andar = "Walk_Loop";
        ual.correr = "Sprint_Loop";
        ual.pular = "Jump_Loop";
        ual.pularInicio = "Jump_Start";
        ual.atacar = "Punch_Jab";
        ual.dano = "Hit_Chest";
        ual.morrer = "Death01";
        resolveClips(v, ual);
        computeNormalization(v, v.def);
    } else {
        TraceLog(LOG_WARNING, "CHAR: modelo '%s' não encontrado; usando o da raça", e.modelo.c_str());
        v = *base;
        v.id = key;
    }
    TraceLog(LOG_INFO, "CHAR: variante %s modelo=%d escala=%.3f clipes=%d,%d,%d,%d,%d", key.c_str(), v.asset,
             v.escalaY, v.clips[0], v.clips[1], v.clips[2], v.clips[3], v.clips[4]);
    variants_.emplace(key, std::move(v));
}

// [mobs] Variante do mob: raça base com modelo/animações próprios (opcionais),
// escala e tinta do mobs.json. Uma por mob, criada na primeira vez que aparece.
void CharacterRenderer::ensureMobVariant(const Entity& e, const MobDef& m) {
    const std::string key = "mob|" + m.id;
    if (variants_.count(key)) return;
    const RaceVisualState* base = findRace(e.racaId);
    if (!base) return;
    RaceVisualState v = *base;
    v.id = key;
    if (!m.modelo.empty()) {
        const int asset = loadAsset(assetsDir_ + "/" + m.modelo);
        if (asset >= 0) {
            v.asset = asset;
            for (int& c : v.clips) c = -1;
            v.def.corpo.largura = 1.0f;
            v.def.visual.largura = 1.0f;
            v.def.visual.escala = 1.0f;
            RaceAnimNames n;
            if (m.temAnim) {
                n = m.anim;
            } else {
                n.parado = "Idle_Loop";
                n.andar = "Walk_Loop";
                n.correr = "Sprint_Loop";
                n.pular = "Jump_Loop";
                n.pularInicio = "Jump_Start";
                n.atacar = "Punch_Jab";
                n.dano = "Hit_Chest";
                n.morrer = "Death01";
            }
            resolveClips(v, n);
        } else {
            TraceLog(LOG_WARNING, "CHAR: modelo do mob '%s' não encontrado; usando o da raça", m.modelo.c_str());
        }
    } else if (m.temAnim && v.asset >= 0) {
        for (int& c : v.clips) c = -1;
        resolveClips(v, m.anim);
    }
    v.def.visual.escala *= m.escala;
    if (v.asset >= 0) computeNormalization(v, v.def);
    if (m.temTinta) v.tinta = Color{m.tinta[0], m.tinta[1], m.tinta[2], 255};
    TraceLog(LOG_INFO, "CHAR: mob %s modelo=%d escala=%.3f clipes=%d,%d,%d,%d,%d", key.c_str(), v.asset, v.escalaY,
             v.clips[0], v.clips[1], v.clips[2], v.clips[3], v.clips[4]);
    variants_.emplace(key, std::move(v));
}

const CharacterRenderer::RaceVisualState* CharacterRenderer::visualFor(const Entity& e) const {
    if (!e.mobId.empty()) {
        if (auto it = variants_.find("mob|" + e.mobId); it != variants_.end()) return &it->second;
    }
    if (!e.modelo.empty()) {
        if (auto it = variants_.find(e.racaId + "|" + e.modelo); it != variants_.end()) return &it->second;
    }
    return findRace(e.racaId);
}

void CharacterRenderer::unload() {
    for (ModelAsset& a : assets_) {
        for (int i = 0; i < a.model.materialCount; ++i) {
            if (i < static_cast<int>(a.originalShaders.size())) {
                a.model.materials[i].shader = a.originalShaders[static_cast<size_t>(i)];
            }
            for (int m = 0; m < kMaxMaterialMaps; ++m) {
                const Texture2D t = a.model.materials[i].maps[m].texture;
                if (t.id > 0 && t.id != rlGetTextureIdDefault()) {
                    // Texturas podem se repetir entre mapas: descarrega uma vez.
                    for (int k = m + 1; k < kMaxMaterialMaps; ++k) {
                        if (a.model.materials[i].maps[k].texture.id == t.id) {
                            a.model.materials[i].maps[k].texture.id = 0;
                        }
                    }
                    UnloadTexture(t);
                }
            }
        }
        UnloadModel(a.model);
        if (a.anims) UnloadModelAnimations(a.anims, a.animCount);
    }
    for (ModelAsset& a : assets_) {  // [roupas]
        for (OutfitShell& sh : a.vestes) {
            for (ShellPart& p : sh.partes) UnloadMesh(p.malha);
        }
    }
    for (auto& kv : pecas3d_) {  // [roupas]
        OutfitModel& om = kv.second;
        if (!om.ok) continue;
        for (int i = 0; i < om.model.materialCount && i < static_cast<int>(om.originais.size()); ++i) {
            om.model.materials[i].shader = om.originais[static_cast<size_t>(i)];
        }
        UnloadModel(om.model);
    }
    pecas3d_.clear();
    assets_.clear();
    if (roupaMatOk_) {
        roupaMat_.shader = roupaShaderPadrao_;  // o da cidade não é nosso
        UnloadMaterial(roupaMat_);
        roupaMatOk_ = false;
    }
    for (WeaponAsset& w : weapons_) UnloadModel(w.model);  // [armas]
    weapons_.clear();
    rastros_.clear();
    races_.clear();
    variants_.clear();
    states_.clear();
    if (holoShader_.id > 0) UnloadShader(holoShader_);
    holoShader_ = Shader{};
    hasSceneShader_ = false;
    loaded_ = false;
}

void CharacterRenderer::setShader(Shader shader) {
    sceneShader_ = shader;
    hasSceneShader_ = shader.id > 0;
}

const CharacterRenderer::RaceVisualState* CharacterRenderer::findRace(const std::string& id) const {
    for (const auto& r : races_) {
        if (r.id == id) return &r;
    }
    return races_.empty() ? nullptr : &races_.front();
}

int CharacterRenderer::resolveClip(const RaceVisualState& r, Clip c) const {
    auto idx = [&](Clip k) { return r.clips[static_cast<int>(k)]; };
    switch (c) {
    case Clip::Correr:
        if (idx(Clip::Correr) >= 0) return idx(Clip::Correr);
        [[fallthrough]];
    case Clip::Andar:
        if (idx(Clip::Andar) >= 0) return idx(Clip::Andar);
        return idx(Clip::Parado);
    case Clip::PularInicio:
        if (idx(Clip::PularInicio) >= 0) return idx(Clip::PularInicio);
        [[fallthrough]];
    case Clip::Pular:
        if (idx(Clip::Pular) >= 0) return idx(Clip::Pular);
        return idx(Clip::Parado);
    case Clip::Agachado:  // [#168] sem os clipes: o de pé (applyCrouch agacha por cima)
        if (idx(c) >= 0) return idx(c);
        return idx(Clip::Parado);
    case Clip::AgachadoAndar:
        if (idx(c) >= 0) return idx(c);
        return idx(Clip::Andar) >= 0 ? idx(Clip::Andar) : idx(Clip::Parado);
    case Clip::Atacar2:
    case Clip::ArmaGolpe:  // [armas] sem o clipe da arma: o soco da raça
        if (idx(Clip::Atacar2) >= 0) return idx(Clip::Atacar2);
        [[fallthrough]];
    case Clip::Atacar:
    case Clip::Dano:
    case Clip::Morrer:
    case Clip::Montado:  // [montarias]
    case Clip::Pastar:   // [fauna]
        if (idx(c) >= 0) return idx(c);
        return idx(Clip::Parado);
    default:
        return idx(Clip::Parado);
    }
}

float CharacterRenderer::clipDuration(const RaceVisualState& r, Clip c) const {
    const int i = resolveClip(r, c);
    if (r.asset < 0 || i < 0) return 1.0f;
    return static_cast<float>(assets_[static_cast<size_t>(r.asset)].anims[i].frameCount) * kFrameTime;
}

// [armas] Clipe e duração levando em conta a arma empunhada da entidade.
int CharacterRenderer::clipIndex(const RaceVisualState& r, const AnimState& s, Clip c) const {
    if (c == Clip::ArmaGolpe && s.armaGolpe >= 0) return s.armaGolpe;
    return resolveClip(r, c);
}

float CharacterRenderer::clipLength(const RaceVisualState& r, const AnimState& s, Clip c) const {
    const int i = clipIndex(r, s, c);
    if (r.asset < 0 || i < 0) return 1.0f;
    return static_cast<float>(assets_[static_cast<size_t>(r.asset)].anims[i].frameCount) * kFrameTime;
}

int CharacterRenderer::loadWeapon(const std::string& path) {
    for (size_t i = 0; i < weapons_.size(); ++i) {
        if (weapons_[i].path == path) return weapons_[i].model.meshCount > 0 ? static_cast<int>(i) : -1;
    }
    WeaponAsset w;
    w.path = path;
    if (FileExists(path.c_str())) w.model = LoadModel(path.c_str());
    if (w.model.meshCount > 0) {
        w.caixa = GetModelBoundingBox(w.model);
        for (int i = 0; i < w.model.materialCount; ++i) w.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color.a = 255;
    } else {
        TraceLog(LOG_WARNING, "CHAR: arma '%s' não encontrada", path.c_str());
    }
    weapons_.push_back(w);
    return w.model.meshCount > 0 ? static_cast<int>(weapons_.size()) - 1 : -1;
}

// [armas] Resolve (uma vez por troca de arma) os clipes de postura e golpe no
// .glb do personagem e carrega o modelo da arma.
void CharacterRenderer::ensureWeapon(const Entity& e, const RaceVisualState& r, AnimState& s) {
    const std::string chave = e.empunhada.empty() ? std::string() : e.empunhada.item + "|" + e.empunhada.modelo;
    if (chave == s.armaItem) return;
    s.armaItem = chave;
    s.armaPostura = s.armaGolpe = s.armaModelo = -1;
    s.armaMao = e.empunhada.mao == "esquerda" ? 1 : 0;
    if (chave.empty() || r.asset < 0) return;
    const ModelAsset& a = assets_[static_cast<size_t>(r.asset)];
    auto achar = [&](const std::string& nome) {
        if (nome.empty()) return -1;
        for (int i = 0; i < a.animCount; ++i) {
            if (nome == a.anims[i].name && a.anims[i].boneCount == a.model.boneCount && a.anims[i].frameCount > 0) return i;
        }
        return -1;
    };
    s.armaPostura = a.maos[s.armaMao].bracoOk() ? achar(e.empunhada.postura) : -1;
    s.armaGolpe = achar(e.empunhada.golpe);
    if (a.maos[s.armaMao].ok()) s.armaModelo = loadWeapon(assetsDir_ + "/" + e.empunhada.modelo);
}

void CharacterRenderer::drawProp(const std::string& modelo, Vector3 pos, float yaw, const BowShape& arco, Color cor) {
    if (modelo.empty() || !loaded_) return;
    const int i = loadWeapon(assetsDir_ + "/" + modelo);
    if (i < 0) return;
    const WeaponAsset& w = weapons_[static_cast<size_t>(i)];
    const Vector3 c = Vector3Scale(Vector3Add(w.caixa.min, w.caixa.max), 0.5f);
    // Lâmina (+Y do modelo) deitada na horizontal, girando devagar.
    const Matrix m = MatrixMultiply(
        MatrixMultiply(MatrixMultiply(w.model.transform, MatrixTranslate(-c.x, -c.y, -c.z)),
                       MatrixMultiply(MatrixRotateZ(PI * 0.5f), MatrixRotateY(yaw))),
        MatrixTranslate(pos.x, pos.y, pos.z));
    for (int k = 0; k < w.model.meshCount; ++k) {
        const int matIdx = w.model.meshMaterial ? w.model.meshMaterial[k] : 0;
        Material mat = w.model.materials[matIdx];
        if (hasSceneShader_) mat.shader = sceneShader_;
        DrawMesh(w.model.meshes[k], mat, m);
    }
    if (!arco.empty()) {  // [#124]
        DrawCylinderEx(Vector3Transform(Vector3{0, arco.pontaY, arco.pontaZ}, m),
                       Vector3Transform(Vector3{0, -arco.pontaY, arco.pontaZ}, m), 0.004f, 0.004f, 5, cor);
    }
}

void CharacterRenderer::update(const Entity& e, float dt) {
    ensureVariant(e);
    const RaceVisualState* r = visualFor(e);
    if (!r) return;
    AnimState& s = states_[e.id];
    if (s.racaId != r->id) {
        s = AnimState{};
        s.racaId = r->id;
    }
    ensureWeapon(e, *r, s);  // [armas]
    s.armaT += dt;
    updateBow(e, s, dt);  // [#124]

    const bool temInicio = r->clips[static_cast<int>(Clip::PularInicio)] >= 0;
    Clip alvo = s.clip;
    float fade = kFadeChao;
    bool reiniciar = false;

    // [combate] morte, golpe e reação ao dano têm prioridade sobre a locomoção.
    auto tem = [&](Clip c) { return r->clips[static_cast<int>(c)] >= 0; };
    if (!s.combateIniciado) {
        s.combateIniciado = true;
        s.golpesVistos = e.combate.golpes;
        s.danosVistos = e.combate.danos;
    }
    const bool novoGolpe = e.combate.golpes != s.golpesVistos;
    const bool novoDano = e.combate.danos != s.danosVistos;
    s.golpesVistos = e.combate.golpes;
    s.danosVistos = e.combate.danos;
    // [golpes] chute procedural: duração por tipo
    auto duracaoChute = [](uint8_t c) { return c == 3 ? kVoadoraDur : c == 2 ? kGiratorioDur : kChuteDur; };
    if (s.chute) {
        s.chuteT += dt * s.ritmoChute;  // [#60] tempo do chute no ritmo do golpe
        if (s.chuteT >= duracaoChute(s.chute) || !e.combate.vivo) s.chute = 0;
    }
    // [#60] ritmo que faz um clipe de `len` s (no ritmo `base`) caber na recarga do golpe.
    auto encaixa = [&](float base, float len) {
        const float alvo = e.combate.recarga * kEncaixe;
        if (alvo <= 0.05f || len <= 0.0f) return base;
        return clampf(len / alvo, base, std::max(base, kRitmoMax));
    };
    const bool temPerna = r->asset >= 0 && assets_[static_cast<size_t>(r->asset)].perna.ok();
    const auto anim = static_cast<StrikeAnim>(e.combate.golpeAnim);
    const bool golpeDePerna = anim == StrikeAnim::Chute || anim == StrikeAnim::ChuteGiratorio ||
                              anim == StrikeAnim::Voadora;
    const bool emAcao = ((s.clip == Clip::Atacar || s.clip == Clip::Atacar2 || s.clip == Clip::Dano ||
                          s.clip == Clip::ArmaGolpe) &&
                         s.time < clipLength(*r, s, s.clip) -
                                      kFadeChao * (s.clip == Clip::ArmaGolpe ? s.ritmoArma
                                                  : s.clip == Clip::Dano ? kRitmoAcao
                                                                          : s.ritmoGolpe)) ||
                        s.chute != 0;
    bool combate = true;
    const bool comArco = r->asset >= 0 && s.armaModelo >= 0 && !e.empunhada.arco.empty() && e.combate.preparoTiro > 0.0f &&
                         assets_[static_cast<size_t>(r->asset)].maos[0].bracoOk() &&
                         assets_[static_cast<size_t>(r->asset)].maos[1].bracoOk();
    if (!e.combate.vivo) {
        alvo = tem(Clip::Morrer) ? Clip::Morrer : Clip::Parado;
        fade = 0.12f;
    } else if (novoGolpe && golpeDePerna && temPerna) {
        // [golpes] chute: perna procedural por cima de parado (ou do pulo, na voadora)
        s.chute = anim == StrikeAnim::Voadora ? 3 : anim == StrikeAnim::ChuteGiratorio ? 2 : 1;
        s.chuteT = 0.0f;
        s.ritmoChute = encaixa(1.0f, duracaoChute(s.chute));  // [#60]
        s.ritmoGolpe = kRitmoAcao;                            // guarda por baixo do chute
        // Base: no ar, o pulo; no chão, a guarda do soco (quadro inicial, mãos altas).
        alvo = !e.noChao ? Clip::Pular : tem(Clip::Atacar) ? Clip::Atacar : Clip::Parado;
        fade = 0.1f;
    } else if (novoGolpe && comArco) {
        // [#124] arco: pernas seguem a locomoção; tronco e braços vêm de applyBow
        s.chute = 0;
        combate = false;
    } else if (novoGolpe && isWeaponStrike(anim) && (s.armaGolpe >= 0 || tem(Clip::Atacar))) {
        // [armas] golpe com a arma empunhada: clipe da arma, no ritmo do golpe
        s.chute = 0;
        s.golpeArma = static_cast<uint8_t>(anim);
        switch (anim) {
        case StrikeAnim::CortePesado: s.ritmoArma = 0.95f; break;
        case StrikeAnim::CorteGiratorio: s.ritmoArma = 1.15f; break;
        case StrikeAnim::Estocada: s.ritmoArma = 1.6f; break;
        case StrikeAnim::Tiro: s.ritmoArma = 1.5f; break;
        case StrikeAnim::Facada: s.ritmoArma = 2.1f; break;    // [#94] adagas: golpes curtos e rápidos
        case StrikeAnim::Esmagar: s.ritmoArma = 0.85f; break;  // pesada: levanta devagar, bate de uma vez
        case StrikeAnim::Rajada: s.ritmoArma = 2.6f; break;    // fuzil: disparo repetido
        case StrikeAnim::Feitico: s.ritmoArma = 1.15f; break;  // cajado: gesto lento e amplo
        default: s.ritmoArma = 1.35f; break;
        }
        // [#60] clipe da arma (ou o soco, sem clipe de arma) cabe na recarga
        s.ritmoArma = encaixa(s.ritmoArma, clipLength(*r, s, Clip::ArmaGolpe));
        alvo = Clip::ArmaGolpe;
        fade = 0.07f;
        reiniciar = true;
        rastros_[e.id].clear();
    } else if (novoGolpe && anim == StrikeAnim::Cross && tem(Clip::Atacar)) {
        alvo = Clip::Atacar2;
        s.ritmoGolpe = encaixa(kRitmoAcao, clipLength(*r, s, tem(Clip::Atacar2) ? Clip::Atacar2 : Clip::Atacar));  // [#60]
        fade = 0.08f;
        reiniciar = true;
    } else if (novoGolpe && tem(Clip::Atacar)) {
        s.chute = 0;
        alvo = Clip::Atacar;
        s.ritmoGolpe = encaixa(kRitmoAcao, clipLength(*r, s, Clip::Atacar));  // [#60]
        fade = 0.08f;
        reiniciar = true;
    } else if (novoDano && tem(Clip::Dano) && s.clip != Clip::Atacar && s.clip != Clip::ArmaGolpe) {
        alvo = Clip::Dano;
        fade = 0.08f;
        reiniciar = true;
    } else if (!emAcao) {
        combate = false;
    }

    if (combate) {
        // Morte, golpe ou reação em andamento: fica com o clipe escolhido acima.
    } else if (e.montaria.ativa()) {  // [montarias] sentado na sela
        alvo = tem(Clip::Montado) ? Clip::Montado : Clip::Parado;
    } else if (!e.noChao) {
        if (!s.noAr) {
            alvo = temInicio ? Clip::PularInicio : Clip::Pular;
            fade = kFadeAr;
        } else if (s.clip == Clip::PularInicio && s.time >= clipDuration(*r, Clip::PularInicio)) {
            alvo = Clip::Pular;
            fade = kFadeAr;
        } else if (s.clip != Clip::PularInicio && s.clip != Clip::Pular) {
            alvo = Clip::Pular;  // caiu de algum lugar
        }
    } else {
        const float v = e.velocidadeAtual;
        const float limiteCorrida = e.velocidade * (s.clip == Clip::Correr ? 1.05f : 1.15f);
        if (e.agachado) alvo = v < kParadoLimite ? Clip::Agachado : Clip::AgachadoAndar;  // [#168]
        else if (v < kParadoLimite) alvo = (e.pastando && tem(Clip::Pastar)) ? Clip::Pastar : Clip::Parado;  // [fauna]
        else if (e.correndo && v > limiteCorrida) alvo = Clip::Correr;
        else alvo = Clip::Andar;
        if (s.noAr) fade = kFadeAterrissar;
    }
    s.noAr = !e.noChao;
    s.agacha = clampf(s.agacha + (e.agachado ? dt : -dt) / kFadeChao, 0.0f, 1.0f);  // [#168]

    if (alvo != s.clip || reiniciar) {
        // Andar <-> correr mantém a fase do passo para não trocar de pé.
        float novoTempo = 0.0f;
        auto passada = [](Clip c) { return c == Clip::Andar || c == Clip::Correr || c == Clip::AgachadoAndar; };
        const bool locomocao = passada(s.clip) && passada(alvo);
        if (locomocao) {
            const float fase = std::fmod(s.time / clipDuration(*r, s.clip), 1.0f);
            novoTempo = fase * clipDuration(*r, alvo);
        }
        s.prevClip = s.clip;
        s.prevTime = s.time;
        s.clip = alvo;
        s.time = novoTempo;
        s.blend = 0.0f;
        s.fade = fade;
    }

    // Velocidade da animação proporcional ao deslocamento (evita "patinar").
    auto rate = [&](Clip c) {
        const float v = e.velocidadeAtual;
        switch (c) {
        case Clip::Andar: return clampf(v / std::max(0.1f, e.velocidade), 0.45f, 1.6f);
        case Clip::Correr:
            return clampf(v / std::max(0.1f, e.velocidade * e.multCorrida), 0.6f, 1.4f);
        case Clip::AgachadoAndar:  // [#168] agachado anda à metade da velocidade
            return clampf(v / std::max(0.1f, e.velocidade * 0.5f), 0.45f, 1.6f);
        case Clip::Atacar:
        case Clip::Atacar2: return s.ritmoGolpe;  // [#60]
        case Clip::Dano: return kRitmoAcao;
        case Clip::ArmaGolpe: return s.ritmoArma;  // [armas]
        default: return 1.0f;
        }
    };
    s.time += dt * rate(s.clip);
    if (s.blend < 1.0f) {
        s.prevTime += dt * rate(s.prevClip);
        s.blend = std::min(1.0f, s.blend + dt / std::max(0.01f, s.fade));
    }
}

CharacterRenderer::PoseRequest CharacterRenderer::makePose(const RaceVisualState& r,
                                                           const AnimState& s) const {
    const bool temInicio = r.clips[static_cast<int>(Clip::PularInicio)] >= 0;
    auto loops = [&](Clip c) { return clipLoops(c) || (c == Clip::Pular && temInicio); };
    PoseRequest p;
    p.arco = s.arco;  // [#124]
    p.mao = s.armaMao;
    p.animA = clipIndex(r, s, s.clip);
    p.timeA = s.time;
    p.loopA = loops(s.clip);
    p.blend = s.blend;
    // [#94] WARLOCK_DEBUG_FASE=0..1: congela o jogador na pose do golpe da arma nesse ponto do clipe (prints).
    static const char* fase = std::getenv("WARLOCK_DEBUG_FASE");
    if (fase && s.armaGolpe >= 0 && s.armaModelo >= 0 && p.arco.peso <= 0.0f) {
        const ModelAnimation& g = assets_[static_cast<size_t>(r.asset)].anims[s.armaGolpe];
        p.animA = s.armaGolpe;
        p.timeA = clampf(static_cast<float>(std::atof(fase)), 0.0f, 1.0f) * static_cast<float>(g.frameCount - 1) * kFrameTime;
        p.loopA = false;
        p.blend = 1.0f;
        return p;
    }
    p.chute = s.chute;  // [golpes]
    if (s.clip == Clip::Montado) p.montado = s.blend;  // [montarias]
    else if (s.prevClip == Clip::Montado) p.montado = 1.0f - s.blend;
    p.chuteT = s.chuteT;
    // [#168] o quanto os clipes já agacham; o resto (golpe, dano, androide, robô) vem de applyCrouch
    {
        auto baixo = [&](Clip c) {
            return (c == Clip::Agachado || c == Clip::AgachadoAndar) && r.clips[static_cast<int>(c)] >= 0;
        };
        const float doClipe = (baixo(s.clip) ? s.blend : 0.0f) + (baixo(s.prevClip) ? 1.0f - s.blend : 0.0f);
        const bool dePe = s.chute || s.clip == Clip::Morrer || s.clip == Clip::Montado;
        p.agacha = dePe ? 0.0f : clampf(s.agacha - doClipe, 0.0f, 1.0f);
    }
    if (s.chute && s.clip == Clip::Atacar) p.timeA = 0.0f;  // guarda parada durante o chute
    if (s.blend < 1.0f) {
        p.animB = clipIndex(r, s, s.prevClip);
        p.timeB = s.prevTime;
        p.loopB = loops(s.prevClip);
    }
    // [armas] braço da arma na postura (o golpe da arma já traz o corpo todo)
    if (s.armaPostura >= 0 && s.clip != Clip::Morrer) {
        p.postura = s.armaPostura;
        p.posturaT = s.armaT;
        p.mao = s.armaMao;
        if (s.clip == Clip::ArmaGolpe) p.posturaPeso = 1.0f - s.blend;
        else if (s.prevClip == Clip::ArmaGolpe && s.blend < 1.0f) p.posturaPeso = s.blend;
        else p.posturaPeso = 1.0f;
    }
    return p;
}

void CharacterRenderer::samplePose(const ModelAnimation& anim, float time, bool loop,
                                   std::vector<Transform>& out) const {
    const int n = anim.frameCount;
    float f = time / kFrameTime;
    if (loop) {
        f = std::fmod(f, static_cast<float>(n));
        if (f < 0.0f) f += static_cast<float>(n);
    } else {
        f = clampf(f, 0.0f, static_cast<float>(n - 1));
    }
    const int i0 = static_cast<int>(f);
    const int i1 = loop ? (i0 + 1) % n : std::min(i0 + 1, n - 1);
    const float t = f - static_cast<float>(i0);
    out.resize(static_cast<size_t>(anim.boneCount));
    for (int b = 0; b < anim.boneCount; ++b) {
        out[static_cast<size_t>(b)] =
            lerpTransform(anim.framePoses[i0][b], anim.framePoses[i1][b], t);
    }
}

// [golpes] Chute procedural sobre a pose (espaço do modelo), seguindo as fases
// do chute de artes marciais: engatilhar (coxa sobe com o joelho bem dobrado),
// estender (a canela estala para a frente no impacto), recolher (volta a
// engatilhar) e apoiar o pé. O tronco inclina para trás (ou para o lado no
// giratório) para equilibrar. Cada segmento gira só no plano do movimento
// (eixo fixo, sem torcer a perna), em torno da própria junta, levando junto
// os ossos filhos.
// [montarias] Pernas de quem monta: a pose sentada da cadeira deixa as coxas
// na horizontal; aqui elas descem em diagonal, abertas para os lados do
// lombo, e as canelas pendem quase na vertical até os estribos.
void CharacterRenderer::applyStraddle(const ModelAsset& a, float peso) const {
    const LegRig& l = a.perna;
    const Model& m = a.model;
    if (!l.ok() || !l.esquerdaOk() || poseA_.size() < static_cast<size_t>(m.boneCount) || peso <= 0.0f) return;
    const Vector3 baixo{0.0f, -1.0f, 0.0f};
    auto descende = [&](int b, int raiz) {
        for (int k = b; k >= 0 && k < m.boneCount; k = m.bones[k].parent) {
            if (k == raiz) return true;
        }
        return false;
    };
    auto pos = [&](int b) { return poseA_[static_cast<size_t>(b)].translation; };
    auto girarEixo = [&](int raiz, const Vector3& eixo, float ang) {
        if (std::fabs(ang) < 1e-5f) return;
        const Quaternion q = QuaternionFromAxisAngle(eixo, ang);
        const Vector3 pivo = pos(raiz);
        for (int b = 0; b < m.boneCount; ++b) {
            if (!descende(b, raiz)) continue;
            Transform& t = poseA_[static_cast<size_t>(b)];
            t.translation = Vector3Add(pivo, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivo), q));
            t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
        }
    };
    // Leva o segmento raiz->filho à direção dada (unitária), com o peso.
    auto apontar = [&](int raiz, int filho, Vector3 alvo) {
        const Vector3 d = Vector3Normalize(Vector3Subtract(pos(filho), pos(raiz)));
        alvo = Vector3Normalize(alvo);
        const Vector3 eixo = Vector3CrossProduct(d, alvo);
        const float s = Vector3Length(eixo);
        if (s < 1e-5f) return;
        const float ang = std::atan2(s, Vector3DotProduct(d, alvo));
        girarEixo(raiz, Vector3Scale(eixo, 1.0f / s), ang * peso);
    };
    const Vector3 f = l.frente;
    for (int lado = 0; lado < 2; ++lado) {
        const Vector3 fora = lado == 0 ? l.lado : Vector3Negate(l.lado);
        const int coxa = lado == 0 ? l.coxa : l.coxaE;
        const int canela = lado == 0 ? l.canela : l.canelaE;
        const int pe = lado == 0 ? l.pe : l.peE;
        // coxa: 35° para a frente e 38° para fora; canela: quase vertical, um pouco para trás e para fora
        apontar(coxa, canela, Vector3Add(Vector3Add(Vector3Scale(baixo, 0.62f), Vector3Scale(f, 0.5f)), Vector3Scale(fora, 0.6f)));
        apontar(canela, pe, Vector3Add(Vector3Add(baixo, Vector3Scale(f, -0.12f)), Vector3Scale(fora, 0.12f)));
    }
}

void CharacterRenderer::applyKick(const ModelAsset& a, const PoseRequest& p) const {
    const LegRig& l = a.perna;
    const Model& m = a.model;
    if (!l.ok() || poseA_.size() < static_cast<size_t>(m.boneCount)) return;
    const float dur = p.chute == 3 ? kVoadoraDur : p.chute == 2 ? kGiratorioDur : kChuteDur;
    const float u = clampf(p.chuteT / dur, 0.0f, 1.0f);
    const float peso = smooth01(0.0f, 0.1f, u) * (1.0f - smooth01(0.85f, 1.0f, u));
    if (peso <= 0.0f) return;

    // Curvas das fases (0..1): coxa erguida e perna esticada.
    const float sobe = smooth01(0.0f, 0.28f, u) * (1.0f - smooth01(0.72f, 1.0f, u));
    const float estica = smooth01(0.3f, 0.42f, u) * (1.0f - smooth01(0.55f, 0.7f, u));
    const bool lateral = p.chute == 1 || p.chute == 2;  // chute normal e giratório: roundhouse
    const float coxaMax = (p.chute == 3 ? 80.0f : lateral ? 85.0f : 82.0f) * DEG2RAD;
    const float joelhoEngatilhado = 125.0f * DEG2RAD;  // dobra no chambre
    const float joelhoImpacto = 8.0f * DEG2RAD;        // quase reto, sem travar
    const float coxa = sobe * coxaMax;
    const float joelho = sobe * (joelhoEngatilhado + (joelhoImpacto - joelhoEngatilhado) * estica);
    const float inclina = sobe * (p.chute == 3 ? 10.0f : lateral ? 14.0f : 5.0f) * DEG2RAD;
    const float bascula = sobe * (lateral ? 12.0f : 15.0f) * DEG2RAD;  // pelve para trás (retroversão)

    const Vector3 baixo{0.0f, -1.0f, 0.0f};
    const Vector3 cima{0.0f, 1.0f, 0.0f};
    auto descende = [&](int b, int raiz) {
        for (int k = b; k >= 0 && k < m.boneCount; k = m.bones[k].parent) {
            if (k == raiz) return true;
        }
        return false;
    };
    auto pos = [&](int b) { return poseA_[static_cast<size_t>(b)].translation; };
    // Gira a subárvore de `raiz` em torno da própria junta, no eixo dado.
    auto girarEixo = [&](int raiz, const Vector3& eixo, float ang) {
        if (std::fabs(ang) < 1e-5f) return;
        const Quaternion q = QuaternionFromAxisAngle(eixo, ang);
        const Vector3 pivo = pos(raiz);
        for (int b = 0; b < m.boneCount; ++b) {
            if (!descende(b, raiz)) continue;
            Transform& t = poseA_[static_cast<size_t>(b)];
            t.translation = Vector3Add(pivo, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivo), q));
            t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
        }
    };
    // Leva o segmento raiz->filho ao ângulo `alvo` (a partir de "para baixo",
    // positivo na direção `dir`), só no plano (baixo, dir), com o peso da fase.
    auto segmento = [&](int raiz, int filho, const Vector3& dir, float alvo) {
        const Vector3 d = Vector3Subtract(pos(filho), pos(raiz));
        const float atual = std::atan2(Vector3DotProduct(d, dir), Vector3DotProduct(d, baixo));
        girarEixo(raiz, Vector3Normalize(Vector3CrossProduct(baixo, dir)), (alvo - atual) * peso);
    };

    // Giratório = roundhouse: a perna sobe pelo lado, quase horizontal, e o
    // quadril vira (giroChute) para a canela entrar de lado no alvo.
    // Chute normal: a perna entra na diagonal (entre o lado e a frente) e o
    // quadril vira só 45°, então a canela chega de frente no alvo e o corpo
    // fica meio de lado, como no roundhouse de muay thai.
    const Vector3 dir = p.chute == 1 ? Vector3Normalize(Vector3Add(l.lado, l.frente)) : lateral ? l.lado : l.frente;
    // Tronco para trás (ou para longe da perna no giratório): o eixo leva "cima" para -dir.
    const Vector3 eixoTras = Vector3Normalize(Vector3CrossProduct(cima, Vector3Negate(dir)));
    // A pelve bascula para trás: o quadril do chute dobra menos (a malha não
    // amassa) e a perna de apoio volta para a vertical, com o joelho destravado.
    if (l.bacia >= 0) girarEixo(l.bacia, eixoTras, bascula * peso);
    if (l.tronco >= 0) girarEixo(l.tronco, eixoTras, inclina * peso);
    if (p.chute != 3 && l.esquerdaOk()) {
        const float apoio = sobe * 12.0f * DEG2RAD;
        segmento(l.coxaE, l.canelaE, l.frente, apoio * 0.5f);
        segmento(l.canelaE, l.peE, l.frente, -apoio * 0.5f);
    }
    segmento(l.coxa, l.canela, dir, coxa);
    segmento(l.canela, l.pe, dir, coxa - joelho);
    // Voadora: a outra perna encolhe (joelho alto, pé junto da coxa).
    if (p.chute == 3 && l.esquerdaOk()) {
        const float encolhe = smooth01(0.0f, 0.25f, u) * (1.0f - smooth01(0.75f, 1.0f, u));
        segmento(l.coxaE, l.canelaE, l.frente, encolhe * 55.0f * DEG2RAD);
        segmento(l.canelaE, l.peE, l.frente, encolhe * (55.0f - 120.0f) * DEG2RAD);
    }
}

float CharacterRenderer::giroChute(const RaceVisualState& r, const AnimState& s) const {
    // [armas] corte giratório: uma volta inteira durante o golpe da arma
    if (s.clip == Clip::ArmaGolpe && s.golpeArma == static_cast<uint8_t>(StrikeAnim::CorteGiratorio)) {
        const float u = s.time / std::max(0.05f, clipLength(r, s, Clip::ArmaGolpe));
        return 2.0f * PI * smooth01(0.08f, 0.7f, u);
    }
    // Chute normal: só a virada de 45° do quadril, sem a volta.
    if (s.chute == 1) {
        const float u = s.chuteT / kChuteDur;
        return 0.25f * PI * smooth01(0.15f, 0.4f, u) * (1.0f - smooth01(0.65f, 0.95f, u));
    }
    if (s.chute != 2) return 0.0f;
    // Uma volta inteira no impulso e, no impacto, mais 90° de quadril virado
    // (o lado da perna de chute fica de frente para o alvo), desfeitos no retorno.
    const float u = s.chuteT / kGiratorioDur;
    const float quadril = smooth01(0.15f, 0.4f, u) * (1.0f - smooth01(0.65f, 0.95f, u));
    return 2.0f * PI * smooth01(0.0f, 0.4f, u) + 0.5f * PI * quadril;
}

void CharacterRenderer::applyPose(const ModelAsset& a, const PoseRequest& p) const {
    const Model& m = a.model;
    if (m.boneCount <= 0 || p.animA < 0) return;
    samplePose(a.anims[p.animA], p.timeA, p.loopA, poseA_);
    if (p.animB >= 0 && p.blend < 1.0f) {
        samplePose(a.anims[p.animB], p.timeB, p.loopB, poseB_);
        for (size_t b = 0; b < poseA_.size(); ++b) {
            poseA_[b] = lerpTransform(poseB_[b], poseA_[b], p.blend);
        }
    }

    if (p.chute) applyKick(a, p);  // [golpes]
    if (p.agacha > 0.0f) applyCrouch(a, p.agacha);  // [#168]
    if (p.montado > 0.0f) applyStraddle(a, p.montado);  // [montarias]
    if (p.piloto) applyRider(a, *p.piloto);  // [pilotar]
    if (p.postura >= 0 && p.posturaPeso > 0.0f) applyPosture(a, p);  // [armas]
    if (p.arco.peso > 0.0f) applyBow(a, p.arco, p.mao);  // [#124]

    // Mesma conta de UpdateModelAnimationBones, sobre a pose misturada.
    boneMatrices_.resize(static_cast<size_t>(m.boneCount));
    for (int b = 0; b < m.boneCount; ++b) {
        const Transform& bind = m.bindPose[b];
        const Transform& out = poseA_[static_cast<size_t>(b)];
        const Quaternion invRot = QuaternionInvert(bind.rotation);
        const Vector3 invTrans = Vector3RotateByQuaternion(Vector3Negate(bind.translation), invRot);
        const Vector3 invScale = Vector3Divide(Vector3One(), bind.scale);
        const Vector3 boneTrans = Vector3Add(
            Vector3RotateByQuaternion(Vector3Multiply(out.scale, invTrans), out.rotation),
            out.translation);
        const Quaternion boneRot = QuaternionMultiply(out.rotation, invRot);
        const Vector3 boneScale = Vector3Multiply(out.scale, invScale);
        boneMatrices_[static_cast<size_t>(b)] = MatrixMultiply(
            MatrixMultiply(QuaternionToMatrix(boneRot),
                           MatrixTranslate(boneTrans.x, boneTrans.y, boneTrans.z)),
            MatrixScale(boneScale.x, boneScale.y, boneScale.z));
    }
}

// Skinning na CPU: funciona com qualquer shader de iluminação (o da cidade não
// precisa saber de ossos). Normais giram sem a translação do osso.
void CharacterRenderer::skin(const ModelAsset& a) const { skinModel(a.model, boneMatrices_); }

// [roupas] Mesmo skinning para qualquer modelo, com as matrizes de ossos já na ordem dele.
void CharacterRenderer::skinModel(const Model& model, const std::vector<Matrix>& bones) const {
    if (bones.empty()) return;
    for (int mi = 0; mi < model.meshCount; ++mi) {
        Mesh& mesh = model.meshes[mi];
        if (!mesh.boneIds || !mesh.boneWeights || !mesh.animVertices) continue;
        const int nv = mesh.vertexCount;
        const size_t nb = bones.size();
        for (int v = 0; v < nv; ++v) {
            const Vector3 base{mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]};
            const Vector3 nrm = mesh.normals
                ? Vector3{mesh.normals[v * 3], mesh.normals[v * 3 + 1], mesh.normals[v * 3 + 2]}
                : Vector3{0, 1, 0};
            Vector3 pv{0, 0, 0};
            Vector3 pn{0, 0, 0};
            float total = 0.0f;
            for (int j = 0; j < 4; ++j) {
                const float w = mesh.boneWeights[v * 4 + j];
                const unsigned bone = mesh.boneIds[v * 4 + j];
                if (w <= 0.0f || bone >= nb) continue;
                const Matrix& bm = bones[bone];
                pv.x += (bm.m0 * base.x + bm.m4 * base.y + bm.m8 * base.z + bm.m12) * w;
                pv.y += (bm.m1 * base.x + bm.m5 * base.y + bm.m9 * base.z + bm.m13) * w;
                pv.z += (bm.m2 * base.x + bm.m6 * base.y + bm.m10 * base.z + bm.m14) * w;
                pn.x += (bm.m0 * nrm.x + bm.m4 * nrm.y + bm.m8 * nrm.z) * w;
                pn.y += (bm.m1 * nrm.x + bm.m5 * nrm.y + bm.m9 * nrm.z) * w;
                pn.z += (bm.m2 * nrm.x + bm.m6 * nrm.y + bm.m10 * nrm.z) * w;
                total += w;
            }
            if (total <= 0.0f) {
                pv = base;
                pn = nrm;
            }
            mesh.animVertices[v * 3] = pv.x;
            mesh.animVertices[v * 3 + 1] = pv.y;
            mesh.animVertices[v * 3 + 2] = pv.z;
            if (mesh.animNormals) {
                const Vector3 nn = Vector3Normalize(pn);
                mesh.animNormals[v * 3] = nn.x;
                mesh.animNormals[v * 3 + 1] = nn.y;
                mesh.animNormals[v * 3 + 2] = nn.z;
            }
        }
        rlUpdateVertexBuffer(mesh.vboId[0], mesh.animVertices, nv * 3 * static_cast<int>(sizeof(float)), 0);
        if (mesh.animNormals) {
            rlUpdateVertexBuffer(mesh.vboId[2], mesh.animNormals,
                                 nv * 3 * static_cast<int>(sizeof(float)), 0);
        }
    }
}

void CharacterRenderer::computeNormalization(RaceVisualState& r, const RaceDef& def) const {
    float minY = 0.0f;
    float altura = 0.0f;
    if (r.asset >= 0) {
        const ModelAsset& a = assets_[static_cast<size_t>(r.asset)];
        BoundingBox box = GetModelBoundingBox(a.model);
        const int idle = r.clips[static_cast<int>(Clip::Parado)];
        if (idle >= 0 && a.model.boneCount > 0) {
            // Mede a pose parada já deformada (a pose de ligação pode ser T-pose).
            PoseRequest p;
            p.animA = idle;
            applyPose(a, p);
            skin(a);
            box = BoundingBox{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
            for (int mi = 0; mi < a.model.meshCount; ++mi) {
                const Mesh& mesh = a.model.meshes[mi];
                const float* src = mesh.animVertices ? mesh.animVertices : mesh.vertices;
                for (int v = 0; v < mesh.vertexCount; ++v) {
                    const Vector3 p3 = Vector3Transform(
                        Vector3{src[v * 3], src[v * 3 + 1], src[v * 3 + 2]}, a.model.transform);
                    box.min = Vector3Min(box.min, p3);
                    box.max = Vector3Max(box.max, p3);
                }
            }
        }
        minY = box.min.y;
        altura = box.max.y - box.min.y;
    }
    if (altura <= 0.01f) {
        r.escalaY = r.escalaXZ = 1.0f;
        r.offsetY = 0.0f;
        return;
    }
    r.escalaY = def.corpo.altura / altura * def.visual.escala;
    r.escalaXZ = r.escalaY * def.corpo.largura * def.visual.largura;
    r.offsetY = -minY * r.escalaY;
}

void CharacterRenderer::drawModel(const RaceVisualState& r, const PoseRequest& pose,
                                  Vector3 pos, float yaw, const Outfit* vestes) const {
    const ModelAsset& a = assets_[static_cast<size_t>(r.asset)];
    applyPose(a, pose);
    skin(a);

    const Matrix transform = bodyTransform(r, a, pos, yaw);
    if (vestes) afundaCorpoSobRoupa(r, a, *vestes);  // [roupas] sem pele furando o tecido

    if (r.holografico && holoShader_.id > 0) {
        const float t = static_cast<float>(GetTime());
        SetShaderValue(holoShader_, holoTimeLoc_, &t, SHADER_UNIFORM_FLOAT);
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
    }
    for (int i = 0; i < a.model.meshCount; ++i) {
        const int matIdx = a.model.meshMaterial ? a.model.meshMaterial[i] : 0;
        Material& mat = a.model.materials[matIdx];
        if (r.holografico && holoShader_.id > 0) mat.shader = holoShader_;
        else if (hasSceneShader_) mat.shader = sceneShader_;
        else mat.shader = a.originalShaders[static_cast<size_t>(matIdx)];
        const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = ColorTint(original, r.tinta);
        DrawMesh(a.model.meshes[i], mat, transform);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
    }
    if (vestes && !vestes->empty()) drawOutfit(r, a, *vestes, transform);  // [roupas] sobre o corpo já deformado
    if (r.holografico && holoShader_.id > 0) {
        EndBlendMode();
        rlEnableDepthMask();
    }
}

// [roupas] As omoplatas e os ombros do corpo furam o modelo da roupa (a malha do corpo fica por fora do tecido
// em alguns pontos e a pele aparecia como buracos nas costas). A pele que a peça cobre é recolhida para dentro
// depois do skinning e antes de desenhar o corpo; a que fica à mostra (antebraço de manga curta, pescoço) não muda.
// Nos corpos de lataria (sem o esqueleto UAL) as peças já nascem por fora.
void CharacterRenderer::afundaCorpoSobRoupa(const RaceVisualState& r, const ModelAsset& a, const Outfit& o) const {
    if (!a.esqueletoUal) return;
    const std::string raca = r.id.substr(0, r.id.find('|'));
    std::vector<const OutfitModel*> pecas;
    for (const WornPiece* p : {&o.torso, &o.pernas, &o.maos, &o.pes}) {
        const OutfitModel* om = p->empty() ? nullptr : outfitModel(p->pasta(), raca, a, p->tingida ? &p->tinta : nullptr);
        if (om && om->recolhe.size() == static_cast<size_t>(a.model.meshCount)) pecas.push_back(om);
    }
    sombreiaPeleCoberta(a, pecas);
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        Mesh& mesh = a.model.meshes[mi];
        if (!mesh.animVertices || !mesh.animNormals) continue;
        bool mudou = false;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            float d = 0.0f;
            for (const OutfitModel* om : pecas) {
                const std::vector<float>& rec = om->recolhe[static_cast<size_t>(mi)];
                if (!rec.empty()) d = std::max(d, rec[static_cast<size_t>(v)]);
            }
            if (d <= 0.0f) continue;
            for (int k = 0; k < 3; ++k) mesh.animVertices[v * 3 + k] -= mesh.animNormals[v * 3 + k] * d;
            mudou = true;
        }
        if (mudou) rlUpdateVertexBuffer(mesh.vboId[0], mesh.animVertices, mesh.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
    }
}

// [roupas] Pernas e pés cobertos ficam escuros: ao correr, a costura da calça e a sola da bota abrem frestas, e
// nelas passa a aparecer sombra em vez de pele. O corpo é compartilhado, então a cor só muda quando a roupa muda.
void CharacterRenderer::sombreiaPeleCoberta(const ModelAsset& a, const std::vector<const OutfitModel*>& pecas) const {
    if (a.sombreadas == pecas) return;
    a.sombreadas = pecas;
    std::vector<unsigned char> cores;
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        Mesh& mesh = a.model.meshes[mi];
        if (mesh.vertexCount <= 0) continue;
        const size_t n = static_cast<size_t>(mesh.vertexCount);
        std::vector<float> luz(n, 1.0f);
        bool alguma = false;
        for (const OutfitModel* om : pecas) {
            const std::vector<float>& som = om->sombra[static_cast<size_t>(mi)];
            for (size_t v = 0; v < som.size(); ++v) {
                luz[v] = std::min(luz[v], 1.0f - 0.94f * som[v]);
                alguma = alguma || som[v] > 0.0f;
            }
        }
        cores.assign(n * 4, 255);
        if (mesh.colors) std::copy(mesh.colors, mesh.colors + n * 4, cores.begin());
        for (size_t v = 0; v < n; ++v) {
            if (luz[v] >= 1.0f) continue;
            for (size_t k = 0; k < 3; ++k) cores[v * 4 + k] = static_cast<unsigned char>(static_cast<float>(cores[v * 4 + k]) * luz[v]);
            cores[v * 4 + 3] = 255;
        }
        if (mesh.vboId[3] != 0) {
            rlUpdateVertexBuffer(mesh.vboId[3], cores.data(), static_cast<int>(cores.size()), 0);
        } else if (alguma) {
            rlEnableVertexArray(mesh.vaoId);
            mesh.vboId[3] = rlLoadVertexBuffer(cores.data(), static_cast<int>(cores.size()), true);
            rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE, true, 0, 0);
            rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR);
            rlDisableVertexArray();
        }
    }
}

// [roupas] Quanto cada vértice do corpo recua sob a peça: cheio onde há tecido encostado e zero longe dele, medido
// uma vez com os dois na pose de repouso. Membros finos recuam menos, para a malha não virar do avesso.
void CharacterRenderer::measureCoverage(const Model& corpo, OutfitModel& om) const {
    om.recolhe.assign(static_cast<size_t>(corpo.meshCount), {});
    om.sombra.assign(static_cast<size_t>(corpo.meshCount), {});
    if (corpo.boneCount <= 0) return;
    const BoundingBox caixa = GetModelBoundingBox(corpo);
    const float altura = caixa.max.y - caixa.min.y;
    if (altura <= 0.0f) return;
    const float longe = altura * 0.060f;  // no tronco e nas pernas o tecido chega a ficar bem dentro das costas largas
    const float longeBraco = altura * 0.026f;  // no antebraço, só o tecido encostado: a manga pode acabar no meio
    auto celula = [&](const float* p) {
        auto c = [&](float x) { return static_cast<uint64_t>(static_cast<int64_t>(std::floor(x / longe)) + (1 << 20)); };
        return std::array<uint64_t, 3>{c(p[0]), c(p[1]), c(p[2])};
    };
    auto chave = [](uint64_t x, uint64_t y, uint64_t z) { return (x << 42) | (y << 21) | z; };
    std::unordered_map<uint64_t, std::vector<Vector3>> grade;
    auto anota = [&](Vector3 p) {
        const auto c = celula(&p.x);
        grade[chave(c[0], c[1], c[2])].push_back(p);
    };
    // Pontos sobre a superfície da peça, não só nos vértices: nas costas há triângulos largos.
    const float passo = altura * 0.012f;
    for (int mi = 0; mi < om.model.meshCount; ++mi) {
        const Mesh& mesh = om.model.meshes[mi];
        if (!mesh.vertices) continue;
        auto vert = [&](int i) {
            const float* p = mesh.vertices + (mesh.indices ? mesh.indices[i] : i) * 3;
            return Vector3{p[0], p[1], p[2]};
        };
        for (int t = 0; t < mesh.triangleCount; ++t) {
            const Vector3 p0 = vert(t * 3), p1 = vert(t * 3 + 1), p2 = vert(t * 3 + 2);
            const float maior = std::max({Vector3Distance(p0, p1), Vector3Distance(p1, p2), Vector3Distance(p2, p0)});
            const int n = std::clamp(static_cast<int>(std::ceil(maior / passo)), 1, 12);
            if (n == 1) {
                anota(Vector3Scale(Vector3Add(Vector3Add(p0, p1), p2), 1.0f / 3.0f));
                continue;
            }
            for (int i = 0; i <= n; ++i) {
                for (int k = 0; k <= n - i; ++k) {
                    const float u = static_cast<float>(i) / static_cast<float>(n);
                    const float w = static_cast<float>(k) / static_cast<float>(n);
                    anota(Vector3Add(p0, Vector3Add(Vector3Scale(Vector3Subtract(p1, p0), u),
                                                    Vector3Scale(Vector3Subtract(p2, p0), w))));
                }
            }
        }
    }
    std::vector<bool> ehBraco(static_cast<size_t>(corpo.boneCount), false);
    std::vector<bool> ehPerna(static_cast<size_t>(corpo.boneCount), false);
    std::vector<float> recuo(static_cast<size_t>(corpo.boneCount), 0.0f);
    for (int b = 0; b < corpo.boneCount; ++b) {
        static constexpr float kRecuo[] = {0.0f, 0.054f, 0.044f, 0.004f, 0.016f};  // fração da altura, por região
        const int reg = boneRegion(corpo.bones[b].name);
        if (reg < 0) continue;
        const bool braco = std::strstr(corpo.bones[b].name, "lowerarm") != nullptr;
        ehPerna[static_cast<size_t>(b)] = reg == 2 || reg == 4;
        ehBraco[static_cast<size_t>(b)] = braco || reg == 3;
        recuo[static_cast<size_t>(b)] = altura * (braco ? 0.013f : kRecuo[reg]);
    }
    for (int mi = 0; mi < corpo.meshCount; ++mi) {
        const Mesh& mesh = corpo.meshes[mi];
        if (!mesh.vertices || !mesh.boneIds || !mesh.boneWeights) continue;
        // Só a pele recua; avental, barba e cabelo são malhas à parte e bem mais curtas que o corpo.
        const BoundingBox cm = GetMeshBoundingBox(mesh);
        if (cm.max.y - cm.min.y < altura * 0.6f) continue;
        std::vector<float>& rec = om.recolhe[static_cast<size_t>(mi)];
        std::vector<float>& som = om.sombra[static_cast<size_t>(mi)];
        rec.assign(static_cast<size_t>(mesh.vertexCount), 0.0f);
        som.assign(static_cast<size_t>(mesh.vertexCount), 0.0f);
        for (int v = 0; v < mesh.vertexCount; ++v) {
            float max = 0.0f, pesoBraco = 0.0f, pesoPerna = 0.0f;
            for (int j = 0; j < 4; ++j) {
                const size_t osso = mesh.boneIds[v * 4 + j];
                if (osso >= recuo.size()) continue;
                max += recuo[osso] * mesh.boneWeights[v * 4 + j];
                if (ehPerna[osso]) pesoPerna += mesh.boneWeights[v * 4 + j];
                if (ehBraco[osso]) pesoBraco += mesh.boneWeights[v * 4 + j];
            }
            if (max <= 0.0f) continue;
            const float alcance = longe + (longeBraco - longe) * std::min(1.0f, pesoBraco);
            const float* p = mesh.vertices + v * 3;
            const auto c = celula(p);
            // Distância com o lado pesando mais que a profundidade: a pele logo depois da barra da peça não recua.
            const float* n = mesh.normals ? mesh.normals + v * 3 : nullptr;
            const float lado = alcance / (altura * 0.022f);
            float d2 = longe * longe;
            for (uint64_t x = c[0] - 1; x <= c[0] + 1; ++x) {
                for (uint64_t y = c[1] - 1; y <= c[1] + 1; ++y) {
                    for (uint64_t z = c[2] - 1; z <= c[2] + 1; ++z) {
                        const auto it = grade.find(chave(x, y, z));
                        if (it == grade.end()) continue;
                        for (const Vector3& q : it->second) {
                            const float dx = p[0] - q.x, dy = p[1] - q.y, dz = p[2] - q.z;
                            const float fundo = n ? dx * n[0] + dy * n[1] + dz * n[2] : 0.0f;
                            const float total = dx * dx + dy * dy + dz * dz;
                            d2 = std::min(d2, n ? fundo * fundo + (total - fundo * fundo) * lado * lado : total);
                        }
                    }
                }
            }
            const float coberto = clampf((alcance - std::sqrt(d2)) / (alcance * 0.4f), 0.0f, 1.0f);
            rec[static_cast<size_t>(v)] = max * coberto;
            som[static_cast<size_t>(v)] = coberto * std::min(1.0f, pesoPerna);
        }
    }
}

// [roupas] Monta a camada de uma região: escolhe os vértices com peso >= 0,5
// nos ossos da região (na cabeça, só da altura dos olhos para cima: capacete
// com o rosto livre) e os triângulos que têm os três. Bordas da região (peso
// dividido com outra: gola, punhos, cintura), a faixa do visor e uma faixa no
// peito ficam claras (neon); o resto, escuro. A cor vem do item ao desenhar.
void CharacterRenderer::buildShell(const ModelAsset& a, int regiao) const {
    OutfitShell& sh = a.vestes[regiao];
    sh.pronto = true;
    const Model& m = a.model;
    if (m.boneCount <= 0) return;
    std::vector<int> ossos(static_cast<size_t>(m.boneCount));
    for (int b = 0; b < m.boneCount; ++b) ossos[static_cast<size_t>(b)] = boneRegion(m.bones[b].name);

    float minY = FLT_MAX, maxY = -FLT_MAX;  // altura do corpo (espaço da malha)
    float rMin = FLT_MAX, rMax = -FLT_MAX;  // altura da região
    std::vector<std::vector<float>> pesos(static_cast<size_t>(m.meshCount));
    for (int mi = 0; mi < m.meshCount; ++mi) {
        const Mesh& mesh = m.meshes[mi];
        if (!mesh.vertices) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            minY = std::min(minY, mesh.vertices[v * 3 + 1]);
            maxY = std::max(maxY, mesh.vertices[v * 3 + 1]);
        }
        if (!mesh.boneIds || !mesh.boneWeights || !mesh.normals) continue;
        std::vector<float>& p = pesos[static_cast<size_t>(mi)];
        p.assign(static_cast<size_t>(mesh.vertexCount), 0.0f);
        for (int v = 0; v < mesh.vertexCount; ++v) {
            for (int j = 0; j < 4; ++j) {
                const unsigned osso = mesh.boneIds[v * 4 + j];
                if (osso < ossos.size() && ossos[osso] == regiao) p[static_cast<size_t>(v)] += mesh.boneWeights[v * 4 + j];
            }
            if (p[static_cast<size_t>(v)] >= 0.5f) {
                rMin = std::min(rMin, mesh.vertices[v * 3 + 1]);
                rMax = std::max(rMax, mesh.vertices[v * 3 + 1]);
            }
        }
    }
    if (maxY <= minY || rMax <= rMin) return;
    static constexpr float kAfasta[kRegioesRoupa] = {0.02f, 0.011f, 0.009f, 0.0025f, 0.006f, 0.0f};  // fração da altura do corpo
    sh.afasta = (maxY - minY) * kAfasta[regiao];

    for (int mi = 0; mi < m.meshCount; ++mi) {
        const std::vector<float>& p = pesos[static_cast<size_t>(mi)];
        if (p.empty()) continue;
        const Mesh& mesh = m.meshes[mi];
        auto fracao = [&](int v) { return (mesh.vertices[v * 3 + 1] - rMin) / (rMax - rMin); };
        auto escolhido = [&](int v) { return p[static_cast<size_t>(v)] >= 0.5f && (regiao != 0 || fracao(v) >= 0.42f); };
        const int tris = mesh.indices ? mesh.triangleCount : mesh.vertexCount / 3;
        auto vert = [&](int t, int k) { return mesh.indices ? static_cast<int>(mesh.indices[t * 3 + k]) : t * 3 + k; };
        std::vector<int> novo(static_cast<size_t>(mesh.vertexCount), -1);
        ShellPart parte;
        parte.mesh = mi;
        std::vector<unsigned short> indices;
        for (int t = 0; t < tris; ++t) {
            const int v0 = vert(t, 0), v1 = vert(t, 1), v2 = vert(t, 2);
            if (!escolhido(v0) || !escolhido(v1) || !escolhido(v2)) continue;
            for (int v : {v0, v1, v2}) {
                int& n = novo[static_cast<size_t>(v)];
                if (n < 0) {
                    n = static_cast<int>(parte.origem.size());
                    parte.origem.push_back(v);
                }
                indices.push_back(static_cast<unsigned short>(n));
            }
        }
        const int nv = static_cast<int>(parte.origem.size());
        if (nv == 0 || nv > 65535) continue;
        Mesh& out = parte.malha;
        out.vertexCount = nv;
        out.triangleCount = static_cast<int>(indices.size() / 3);
        out.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned>(nv * 3 * sizeof(float))));
        out.normals = static_cast<float*>(MemAlloc(static_cast<unsigned>(nv * 3 * sizeof(float))));
        out.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned>(nv * 2 * sizeof(float))));
        out.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned>(nv * 4)));
        out.indices = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned>(indices.size() * sizeof(unsigned short))));
        std::copy(indices.begin(), indices.end(), out.indices);
        for (int i = 0; i < nv; ++i) {
            const int v = parte.origem[static_cast<size_t>(i)];
            for (int k = 0; k < 3; ++k) {
                out.vertices[i * 3 + k] = mesh.vertices[v * 3 + k];
                out.normals[i * 3 + k] = mesh.normals[v * 3 + k];
            }
            const float f = fracao(v);
            const bool borda = p[static_cast<size_t>(v)] < 0.85f;
            const bool faixa = (regiao == 0 && f < 0.5f) || (regiao == 1 && f > 0.6f && f < 0.66f);
            const unsigned char c = (borda || faixa) ? 255 : 92;
            out.colors[i * 4] = out.colors[i * 4 + 1] = out.colors[i * 4 + 2] = c;
            out.colors[i * 4 + 3] = 255;
        }
        UploadMesh(&out, true);
        sh.partes.push_back(std::move(parte));
    }
}

// [roupas] Modelo 3D da peça: assets/models/outfits/<item>/<raça>.glb (feito por
// tools/blender/criar_roupas.py), riggado no esqueleto UAL da raça. Cada peça é
// carregada uma vez por raça; os ossos são ligados pelo nome ao corpo, que já está
// na pose do quadro (boneMatrices_). Materiais com emissão (faixas neon) brilham.
const CharacterRenderer::OutfitModel* CharacterRenderer::outfitModel(const std::string& item, const std::string& raca,
                                                                     const ModelAsset& corpo,
                                                                     const std::array<uint8_t, 3>* tinta) const {
    std::string key = item + "|" + raca;
    if (tinta) key += "|" + std::to_string((*tinta)[0]) + "," + std::to_string((*tinta)[1]) + "," + std::to_string((*tinta)[2]);
    OutfitModel& om = pecas3d_[key];
    if (om.tentou) return om.ok ? &om : nullptr;
    om.tentou = true;
    const std::string path = assetsDir_ + "/models/outfits/" + item + "/" + raca + ".glb";
    if (!FileExists(path.c_str())) return nullptr;
    om.model = LoadModel(path.c_str());
    if (om.model.meshCount <= 0 || om.model.boneCount <= 0) {
        UnloadModel(om.model);
        om.model = Model{};
        return nullptr;
    }
    om.mapa.assign(static_cast<size_t>(om.model.boneCount), -1);
    for (int b = 0; b < om.model.boneCount; ++b) {
        for (int c = 0; c < corpo.model.boneCount; ++c) {
            if (std::strcmp(om.model.bones[b].name, corpo.model.bones[c].name) == 0) {
                om.mapa[static_cast<size_t>(b)] = c;
                break;
            }
        }
    }
    for (int i = 0; i < om.model.materialCount; ++i) {
        om.originais.push_back(om.model.materials[i].shader);
        om.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color.a = 255;
    }
    // Infla a peça pela normal: o ajuste feito no Blender deixa trechos da malha do corpo
    // (costas, omoplatas) um pouco por fora da roupa, e a pele aparecia como buracos.
    constexpr float kInfla = 0.008f;  // metros no espaço do modelo
    for (int mi = 0; mi < om.model.meshCount; ++mi) {
        Mesh& mesh = om.model.meshes[mi];
        if (!mesh.vertices || !mesh.normals) continue;
        for (int v = 0; v < mesh.vertexCount * 3; ++v) mesh.vertices[v] += mesh.normals[v] * kInfla;
        if (mesh.vboId && mesh.vboId[0] > 0) rlUpdateVertexBuffer(mesh.vboId[0], mesh.vertices, mesh.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
    }
    for (int mi = 0; mi < om.model.meshCount; ++mi) {  // vértice transparente vira branco (ver loadAsset)
        Mesh& mesh = om.model.meshes[mi];
        if (!mesh.colors) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            unsigned char* c = mesh.colors + v * 4;
            if (c[3] < 128) c[0] = c[1] = c[2] = c[3] = 255;
        }
        if (mesh.vboId && mesh.vboId[3] > 0) rlUpdateVertexBuffer(mesh.vboId[3], mesh.colors, mesh.vertexCount * 4, 0);
    }
    if (tinta) tintOutfit(om.model, *tinta);  // [roupas] tintura ou variante de cor
    if (corpo.esqueletoUal) measureCoverage(corpo.model, om);
    om.ok = true;
    return &om;
}

bool CharacterRenderer::drawOutfitModel(const RaceVisualState& r, const ModelAsset& corpo, const WornPiece& peca,
                                        const Matrix& transform) const {
    const std::string raca = r.id.substr(0, r.id.find('|'));
    const OutfitModel* om = outfitModel(peca.pasta(), raca, corpo, peca.tingida ? &peca.tinta : nullptr);
    if (!om) return false;
    std::vector<Matrix>& ossos = ossosPeca_;
    ossos.assign(om->mapa.size(), MatrixIdentity());
    for (size_t b = 0; b < om->mapa.size(); ++b) {
        if (om->mapa[b] >= 0 && static_cast<size_t>(om->mapa[b]) < boneMatrices_.size()) {
            ossos[b] = boneMatrices_[static_cast<size_t>(om->mapa[b])];
        }
    }
    skinModel(om->model, ossos);
    const bool holo = r.holografico && holoShader_.id > 0;
    const int emissivoLoc = hasSceneShader_ ? GetShaderLocation(sceneShader_, "emissive") : -1;
    for (int i = 0; i < om->model.meshCount; ++i) {
        const int matIdx = om->model.meshMaterial ? om->model.meshMaterial[i] : 0;
        Material& mat = om->model.materials[matIdx];
        if (holo) mat.shader = holoShader_;
        else if (hasSceneShader_) mat.shader = sceneShader_;
        else mat.shader = om->originais[static_cast<size_t>(matIdx)];
        const Color em = mat.maps[MATERIAL_MAP_EMISSION].color;
        const bool neon = em.r + em.g + em.b > 60;
        // [roupas] raridade: épico e lendário brilham também fora das faixas neon (lendário pulsa)
        const float brilho = peca.brilho * (peca.pulsa ? 0.65f + 0.35f * std::sin(static_cast<float>(GetTime()) * 3.0f) : 1.0f);
        if ((neon || brilho > 0.0f) && emissivoLoc >= 0) {
            const float v = neon ? 1.0f + brilho : brilho;
            SetShaderValue(sceneShader_, emissivoLoc, &v, SHADER_UNIFORM_FLOAT);
        }
        const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        if (holo) mat.maps[MATERIAL_MAP_DIFFUSE].color = ColorTint(mat.maps[MATERIAL_MAP_DIFFUSE].color, r.tinta);
        DrawMesh(om->model.meshes[i], mat, transform);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
        if ((neon || brilho > 0.0f) && emissivoLoc >= 0) {
            const float v = 0.0f;
            SetShaderValue(sceneShader_, emissivoLoc, &v, SHADER_UNIFORM_FLOAT);
        }
    }
    return true;
}

// [roupas] Desenha o que está vestido sobre o corpo na pose já aplicada
// (skin() acabou de deformar animVertices): cada vértice da camada segue o do
// corpo, afastado pela normal.
void CharacterRenderer::drawOutfit(const RaceVisualState& r, const ModelAsset& a, const Outfit& o,
                                   const Matrix& transform) const {
    if (!roupaMatOk_) {
        roupaMat_ = LoadMaterialDefault();
        roupaShaderPadrao_ = roupaMat_.shader;
        roupaMatOk_ = true;
    }
    if (r.holografico && holoShader_.id > 0) roupaMat_.shader = holoShader_;
    else if (hasSceneShader_) roupaMat_.shader = sceneShader_;
    else roupaMat_.shader = roupaShaderPadrao_;
    const WornPiece* pecas[kRegioesRoupa] = {&o.cabeca, &o.torso, &o.pernas, &o.maos, &o.pes, &o.costas};
    for (int regiao = 0; regiao < kRegioesRoupa; ++regiao) {
        if (pecas[regiao]->empty()) continue;
        if (drawOutfitModel(r, a, *pecas[regiao], transform)) continue;  // [roupas] modelo 3D da peça
        OutfitShell& sh = a.vestes[regiao];
        if (!sh.pronto) buildShell(a, regiao);
        roupaMat_.maps[MATERIAL_MAP_DIFFUSE].color = toColor(pecas[regiao]->tingida ? pecas[regiao]->tinta : pecas[regiao]->cor);
        for (ShellPart& parte : sh.partes) {
            const Mesh& src = a.model.meshes[parte.mesh];
            const float* pv = src.animVertices ? src.animVertices : src.vertices;
            const float* pn = src.animNormals ? src.animNormals : src.normals;
            Mesh& out = parte.malha;
            for (int i = 0; i < out.vertexCount; ++i) {
                const int v = parte.origem[static_cast<size_t>(i)];
                for (int k = 0; k < 3; ++k) {
                    out.normals[i * 3 + k] = pn[v * 3 + k];
                    out.vertices[i * 3 + k] = pv[v * 3 + k] + pn[v * 3 + k] * sh.afasta;
                }
            }
            rlUpdateVertexBuffer(out.vboId[0], out.vertices, out.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
            rlUpdateVertexBuffer(out.vboId[2], out.normals, out.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
            DrawMesh(out, roupaMat_, transform);
        }
    }
}

// [armas] Troca o braço da arma (da clavícula para baixo) pelo da postura,
// mantendo o ombro onde a pose atual o deixou: a postura é tomada em relação à
// clavícula e reposta sobre a clavícula da pose atual. O resto do corpo segue
// a locomoção (andar e correr com a espada em guarda).
void CharacterRenderer::applyPosture(const ModelAsset& a, const PoseRequest& p) const {
    const Model& m = a.model;
    const HandRig& h = a.maos[p.mao];
    if (!h.bracoOk() || poseA_.size() < static_cast<size_t>(m.boneCount)) return;
    samplePose(a.anims[p.postura], p.posturaT, true, poseC_);
    if (poseC_.size() < static_cast<size_t>(m.boneCount)) return;
    const Transform& paiA = poseA_[static_cast<size_t>(h.clavicula)];
    const Transform& paiC = poseC_[static_cast<size_t>(h.clavicula)];
    const Quaternion q = QuaternionMultiply(paiA.rotation, QuaternionInvert(paiC.rotation));
    auto descende = [&](int b) {
        for (int k = b; k >= 0 && k < m.boneCount; k = m.bones[k].parent) {
            if (k == h.braco) return true;
        }
        return false;
    };
    const float w = clampf(p.posturaPeso, 0.0f, 1.0f);
    for (int b = 0; b < m.boneCount; ++b) {
        if (!descende(b)) continue;
        const Transform& c = poseC_[static_cast<size_t>(b)];
        Transform alvo;
        alvo.translation = Vector3Add(paiA.translation,
                                      Vector3RotateByQuaternion(Vector3Subtract(c.translation, paiC.translation), q));
        alvo.rotation = QuaternionNormalize(QuaternionMultiply(q, c.rotation));
        alvo.scale = c.scale;
        Transform& t = poseA_[static_cast<size_t>(b)];
        t = lerpTransform(t, alvo, w);
    }
}

Matrix CharacterRenderer::bodyTransform(const RaceVisualState& r, const ModelAsset& a, Vector3 pos, float yaw) const {
    return MatrixMultiply(a.model.transform,
                          MatrixMultiply(MatrixMultiply(MatrixScale(r.escalaXZ, r.escalaY, r.escalaXZ), MatrixRotateY(yaw)),
                                         MatrixTranslate(pos.x, pos.y + r.offsetY, pos.z)));
}

// [armas] Arma na mão. A pegada sai dos ossos da mão na pose atual: o cabo
// atravessa o punho fechado na linha dos nós dos dedos (do mínimo para o
// indicador), um pouco para dentro da palma, e o fio aponta para onde os
// dedos apontam. O modelo da arma tem o cabo na origem, a lâmina em +Y e o
// fio (ou o cano) em +Z, em metros.
void CharacterRenderer::drawWeapon(const Entity& e, const RaceVisualState& r, const AnimState& s, Vector3 pos,
                                   float yaw) const {
    const ModelAsset& a = assets_[static_cast<size_t>(r.asset)];
    const WeaponAsset& w = weapons_[static_cast<size_t>(s.armaModelo)];
    const HandRig& h = a.maos[s.armaMao];
    if (!h.ok() || poseA_.size() < static_cast<size_t>(a.model.boneCount)) return;
    const Matrix corpo = bodyTransform(r, a, pos, yaw);
    auto P = [&](int b) { return Vector3Transform(poseA_[static_cast<size_t>(b)].translation, corpo); };
    const Vector3 punho = P(h.mao);
    const Vector3 medio = P(h.medio);
    const Vector3 indicador = P(h.indicador);
    const Vector3 minimo = P(h.minimo);
    const Vector3 dedos = Vector3Subtract(medio, punho);
    const float mao = Vector3Length(dedos);
    if (mao < 1e-4f) return;
    const Vector3 F = Vector3Scale(dedos, 1.0f / mao);
    Vector3 Y = Vector3Subtract(indicador, minimo);  // do mínimo para o indicador
    Y = Vector3Subtract(Y, Vector3Scale(F, Vector3DotProduct(Y, F)));
    if (Vector3Length(Y) < 1e-5f) return;
    Y = Vector3Normalize(Y);
    // Palma (sistema destro): mão direita = Y x F; a esquerda é espelhada.
    Vector3 palma = Vector3Normalize(Vector3CrossProduct(Y, F));
    if (s.armaMao == 1) palma = Vector3Negate(palma);
    const Vector3 Z = F;
    const Vector3 X = Vector3CrossProduct(Y, Z);
    // Centro do punho fechado: na altura dos nós dos dedos, para dentro da palma.
    const float k = clampf(mao / 0.095f, 0.8f, 1.3f);  // mão maior, arma um pouco maior
    const BowShape& arco = e.empunhada.arco;           // [#124] a mão pega no meio do arco, não na origem
    const Vector3 centro = Vector3Subtract(Vector3Add(Vector3Add(punho, Vector3Scale(dedos, 0.8f)), Vector3Scale(palma, 0.3f * mao)),
                                           Vector3Scale(Z, arco.pega * k));

    Matrix base = MatrixIdentity();
    base.m0 = X.x * k;  base.m1 = X.y * k;  base.m2 = X.z * k;
    base.m4 = Y.x * k;  base.m5 = Y.y * k;  base.m6 = Y.z * k;
    base.m8 = Z.x * k;  base.m9 = Z.y * k;  base.m10 = Z.z * k;
    base.m12 = centro.x; base.m13 = centro.y; base.m14 = centro.z;
    const Matrix transform = MatrixMultiply(w.model.transform, base);
    for (int i = 0; i < w.model.meshCount; ++i) {
        const int matIdx = w.model.meshMaterial ? w.model.meshMaterial[i] : 0;
        Material mat = w.model.materials[matIdx];
        if (hasSceneShader_) mat.shader = sceneShader_;
        DrawMesh(w.model.meshes[i], mat, transform);
    }

    const Color cor{e.empunhada.cor[0], e.empunhada.cor[1], e.empunhada.cor[2], 255};
    const auto golpe = static_cast<StrikeAnim>(s.golpeArma);
    const bool golpeando = s.clip == Clip::ArmaGolpe && e.combate.vivo;
    const float agora = static_cast<float>(GetTime());
    auto local = [&](float x, float y, float z) {
        return Vector3Add(centro, Vector3Add(Vector3Scale(X, x * k), Vector3Add(Vector3Scale(Y, y * k), Vector3Scale(Z, z * k))));
    };

    // [#94] Brilho da raridade: a própria arma desenhada de novo em modo aditivo, para o brilho
    // seguir a silhueta (comum não brilha). Não grava profundidade.
    const int rar = e.empunhada.raridade;
    if (rar >= 1 && e.combate.vivo) {
        const float pulso = rar >= 4 ? 0.7f + 0.3f * std::sin(agora * 3.0f) : 1.0f;
        const Color brilho = withAlphaF(cor, (0.08f + 0.07f * static_cast<float>(rar)) * pulso);
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for (int i = 0; i < w.model.meshCount; ++i) {
            const int matIdx = w.model.meshMaterial ? w.model.meshMaterial[i] : 0;
            const Material& mat = w.model.materials[matIdx];
            const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
            mat.maps[MATERIAL_MAP_DIFFUSE].color = brilho;
            DrawMesh(w.model.meshes[i], mat, transform);
            mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
        }
        EndBlendMode();
        rlEnableDepthMask();
    }

    if (!arco.empty()) {  // [#124] corda e flecha encaixada; a flecha solta é do ProjectileFx
        drawBowString(a, e, s, corpo, centro, X, Y, Z, k);
        return;
    }
    if (golpeando && e.combate.preparoTiro > 0.0f) return;  // [#124] besta: o virote é do ProjectileFx

    // Disparo: clarão na boca do cano e um traço reto para a frente. [#94] Rajada: quatro
    // tiros em sequência; Feitiço: orbe que sai da ponta do cajado e voa para a frente.
    if (golpeando && (golpe == StrikeAnim::Tiro || golpe == StrikeAnim::Rajada || golpe == StrikeAnim::Feitico)) {
        const float dur = clipLength(r, s, Clip::ArmaGolpe) / std::max(0.1f, s.ritmoArma);
        const float tiro = s.time / std::max(0.1f, s.ritmoArma);
        const float disparo = std::min(0.22f, dur * 0.3f);  // instante do tiro no clipe
        const Vector3 frente{std::sin(yaw), 0.0f, std::cos(yaw)};
        if (golpe == StrikeAnim::Feitico) {
            const float dt = tiro - disparo;
            const Vector3 ponta = local(0.0f, w.caixa.max.y, 0.0f);
            const Vector3 boca = s.armaMao == 0 ? ponta : centro;
            if (dt >= 0.0f && dt < 0.55f) {
                const float vida = 1.0f - dt / 0.55f;
                const Vector3 orbe = Vector3Add(boca, Vector3Scale(frente, dt * 16.0f));
                BeginBlendMode(BLEND_ADDITIVE);
                rlDisableDepthMask();
                for (int i = 0; i < 5; ++i) {  // cauda do orbe
                    const Vector3 q = Vector3Subtract(orbe, Vector3Scale(frente, 0.12f * static_cast<float>(i)));
                    DrawSphere(q, (0.11f - 0.016f * static_cast<float>(i)) * (0.6f + 0.4f * vida), withAlphaF(cor, (0.8f - 0.14f * static_cast<float>(i)) * vida));
                }
                DrawSphere(boca, 0.14f * vida + 0.03f, withAlphaF(cor, 0.5f * vida));
                EndBlendMode();
                rlEnableDepthMask();
            }
            return;
        }
        const int tiros = golpe == StrikeAnim::Rajada ? 4 : 1;
        for (int i = 0; i < tiros; ++i) {
            const float dt = tiro - disparo - 0.065f * static_cast<float>(i);
            if (dt < 0.0f || dt >= kTracoVida) continue;
            const float vida = 1.0f - dt / kTracoVida;
            const Vector3 boca = s.armaMao == 0 ? local(0.0f, w.caixa.max.y * 0.85f, w.caixa.max.z) : centro;
            const Vector3 desvio = Vector3Scale(Vector3{std::cos(yaw), 0.0f, -std::sin(yaw)}, 0.03f * (static_cast<float>(i % 3) - 1.0f));
            const Vector3 b2 = Vector3Add(boca, desvio);
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
            DrawSphere(b2, 0.06f * vida + 0.02f, withAlphaF(cor, vida));
            // [#124] halo largo e núcleo claro: o traço aparece também contra o neon da cidade
            const Vector3 ate = Vector3Add(b2, Vector3Scale(frente, 11.0f));
            DrawCylinderEx(b2, ate, 0.045f * vida, 0.015f, 8, withAlphaF(cor, 0.35f * vida));
            DrawCylinderEx(b2, ate, 0.016f * vida, 0.006f, 6, withAlphaF(ColorLerp(cor, WHITE, 0.5f), vida));
            EndBlendMode();
            rlEnableDepthMask();
        }
        return;
    }

    // [#94] Esmagar (armas pesadas): onda de choque no chão, na frente de quem bate, no ponto do golpe.
    if (golpeando && golpe == StrikeAnim::Esmagar) {
        const float dur = clipLength(r, s, Clip::ArmaGolpe) / std::max(0.1f, s.ritmoArma);
        const float impacto = dur * 0.5f;
        const float dt = s.time / std::max(0.1f, s.ritmoArma) - impacto;
        if (dt >= 0.0f && dt < 0.4f) {
            const float u = dt / 0.4f;
            const Vector3 frente{std::sin(yaw), 0.0f, std::cos(yaw)};
            const Vector3 c0{pos.x + frente.x * 1.2f, pos.y + 0.04f, pos.z + frente.z * 1.2f};
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
            for (int i = 0; i < 3; ++i) {
                DrawCircle3D(c0, 0.35f + u * 1.6f + 0.05f * static_cast<float>(i), Vector3{1, 0, 0}, 90.0f,
                             withAlphaF(cor, (1.0f - u) * (0.9f - 0.25f * static_cast<float>(i))));
            }
            for (int i = 0; i < 8; ++i) {  // pedras que saltam
                const float a = 0.785f * static_cast<float>(i);
                const float rr = 0.3f + u * 1.2f;
                DrawSphere(Vector3{c0.x + std::cos(a) * rr, c0.y + std::sin(u * 3.14f) * 0.35f, c0.z + std::sin(a) * rr}, 0.04f, withAlphaF(cor, 1.0f - u));
            }
            EndBlendMode();
            rlEnableDepthMask();
        }
    }

    // Rastro da lâmina durante o golpe (cortes): faixa que some em kRastroVida.
    std::deque<TrailPoint>& rastro = rastros_[e.id];
    while (!rastro.empty() && agora - rastro.front().t > kRastroVida) rastro.pop_front();
    if (golpeando && (rastro.empty() || rastro.back().t < agora)) {
        const float base0 = std::max(0.12f, w.caixa.max.y * 0.25f);
        rastro.push_back({local(0.0f, base0, 0.0f), local(0.0f, w.caixa.max.y, 0.0f), agora});
    }
    if (rastro.size() < 2) return;
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    for (size_t i = 1; i < rastro.size(); ++i) {
        const TrailPoint& p0 = rastro[i - 1];
        const TrailPoint& p1 = rastro[i];
        const float a0 = clampf(1.0f - (agora - p0.t) / kRastroVida, 0.0f, 1.0f);
        const float a1 = clampf(1.0f - (agora - p1.t) / kRastroVida, 0.0f, 1.0f);
        const unsigned char c0 = static_cast<unsigned char>(170.0f * a0);
        const unsigned char c1 = static_cast<unsigned char>(170.0f * a1);
        auto v = [&](const Vector3& q, unsigned char al) {
            rlColor4ub(cor.r, cor.g, cor.b, al);
            rlVertex3f(q.x, q.y, q.z);
        };
        v(p0.base, 0); v(p0.ponta, c0); v(p1.ponta, c1);
        v(p0.base, 0); v(p1.ponta, c1); v(p1.base, 0);
    }
    rlEnd();
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void CharacterRenderer::drawProcedural(const RaceVisualState& r, Vector3 pos, float yaw,
                                       float walkPhase, float swing) const {
    const BodyProportions& c = r.corpo;
    const float h = c.altura;
    const float soma = 0.47f * c.pernas + 0.33f * c.tronco + 0.13f * c.cabeca;
    const float k = h / std::max(0.1f, soma);
    const float perna = 0.47f * c.pernas * k;
    const float tronco = 0.33f * c.tronco * k;
    const float cabeca = 0.13f * c.cabeca * k;
    const float larg = 0.17f * h * c.largura;
    const float raioMembro = 0.055f * h * c.largura;
    const Color cor = ColorTint(r.cor, r.tinta);
    const Color escura = ColorBrightness(cor, -0.35f);

    const float s = std::sin(walkPhase) * swing;
    auto W = [&](float x, float y, float z) { return localToWorld(pos, yaw, Vector3{x, y, z}); };
    // Pernas
    for (int lado = -1; lado <= 1; lado += 2) {
        const float x = 0.45f * larg * static_cast<float>(lado);
        const float passo = s * static_cast<float>(lado) * perna * 0.45f;
        DrawCapsule(W(x, perna, 0), W(x, raioMembro, passo), raioMembro, 8, 4, escura);
    }
    // Tronco
    DrawCapsule(W(0, perna + raioMembro, 0), W(0, perna + tronco - larg * 0.4f, 0), larg * 0.62f, 10, 6, cor);
    // Braços
    const float ombro = perna + tronco - larg * 0.45f;
    const float braco = tronco * 1.05f * c.bracos;
    for (int lado = -1; lado <= 1; lado += 2) {
        const float x = (larg + raioMembro) * static_cast<float>(lado);
        const float passo = -s * static_cast<float>(lado) * braco * 0.35f;
        DrawCapsule(W(x, ombro, 0), W(x * 1.05f, ombro - braco, passo), raioMembro * 0.9f, 8, 4, cor);
    }
    // Cabeça
    DrawSphere(W(0, perna + tronco + cabeca * 0.5f, 0), cabeca * 0.5f, ColorBrightness(cor, 0.1f));
}

void CharacterRenderer::draw(const Entity& e) const {
    const RaceVisualState* r = visualFor(e);
    if (!r) return;
    AnimState s;
    if (auto it = states_.find(e.id); it != states_.end() && it->second.racaId == r->id) {
        s = it->second;
    }
    const Vector3 pos{e.pos.x, e.pos.y + e.elevacao + e.alturaVoo, e.pos.z};  // [fauna] alturaVoo: bicho voando
    if (r->asset < 0 || r->clips[static_cast<int>(Clip::Parado)] < 0) {
        if (r->asset >= 0) {
            drawModel(*r, PoseRequest{}, pos, e.yaw, &e.vestes);
        } else {
            const float swing = clampf(e.velocidadeAtual / std::max(0.1f, e.velocidade), 0.0f, 1.0f);
            drawProcedural(*r, pos, e.yaw, s.time * 9.0f, e.noChao ? swing : 0.3f);
        }
        return;
    }
    const float yaw = e.yaw + giroChute(*r, s);  // [golpes] giro do chute giratório
    drawModel(*r, makePose(*r, s), pos, yaw, &e.vestes);
    if (s.armaModelo >= 0) drawWeapon(e, *r, s, pos, yaw);  // [armas] usa a pose que acabou de ser aplicada
}

float CharacterRenderer::mountedHipHeight(const Entity& e) const {
    const RaceVisualState* r = visualFor(e);
    if (!r || r->asset < 0) return 0.9f;
    if (auto it = quadrilMontado_.find(r->id); it != quadrilMontado_.end()) return it->second;
    const ModelAsset& a = assets_[static_cast<size_t>(r->asset)];
    float h = 0.5f * r->def.corpo.altura;
    const int clip = r->clips[static_cast<int>(Clip::Montado)];
    if (clip >= 0 && a.perna.bacia >= 0) {
        PoseRequest p;
        p.animA = clip;
        applyPose(a, p);
        const Matrix T = bodyTransform(*r, a, Vector3{0, 0, 0}, 0.0f);
        h = Vector3Transform(poseA_[static_cast<size_t>(a.perna.bacia)].translation, T).y;
    }
    quadrilMontado_[r->id] = h;
    return h;
}

float CharacterRenderer::previewHalfWidth(const std::string& racaId) const {
    const RaceVisualState* r = findRace(racaId);
    if (!r || r->asset < 0) return 0.0f;
    const ModelAsset& a = assets_[static_cast<size_t>(r->asset)];
    if (a.esqueletoUal) return 0.0f;  // em repouso os braços ficam abertos: não serve de medida
    const BoundingBox b = GetModelBoundingBox(a.model);
    // o menor dos dois lados: braços abertos em repouso (androide) não contam, patas abertas nos dois eixos (robô) sim
    return std::min(b.max.x - b.min.x, b.max.z - b.min.z) * 0.70f * r->escalaXZ;
}

void CharacterRenderer::drawPreview(const std::string& racaId, Vector3 pos, float yaw,
                                    float time, const Outfit* vestes, bool correndo) const {
    const RaceVisualState* r = findRace(racaId);
    if (!r) return;
    if (r->asset < 0) {
        drawProcedural(*r, pos, yaw, 0.0f, 0.0f);
        return;
    }
    PoseRequest p;
    p.animA = resolveClip(*r, correndo ? Clip::Correr : Clip::Parado);
    p.timeA = time;
    drawModel(*r, p, pos, yaw, vestes);
}

} // namespace warlock::fe
