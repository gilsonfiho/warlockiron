#include "render/Environment.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

// ---------------------------------------------------------------------------
// Shader iluminado (GLSL 330)
// ---------------------------------------------------------------------------
const char* kLitVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;
void main() {
    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kLitFsBody = R"(
#define MAX_LIGHTS 16
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 ambientColor;
uniform vec3 moonDir;
uniform vec3 moonColor;
uniform vec3 fogColor;
uniform float fogDensity;
uniform vec3 skyTop;
uniform vec3 skyHorizon;
uniform int lightCount;
uniform vec4 lightPosR[MAX_LIGHTS];
uniform vec4 lightColI[MAX_LIGHTS];
uniform float emissive;
uniform float wet;
uniform float time;
out vec4 finalColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }

void main() {
    vec4 tex = texture(texture0, fragTexCoord) * colDiffuse * fragColor;
#ifdef ALPHA_CUT
    if (tex.a < 0.5) discard;
#endif
    vec3 albedo = tex.rgb;
    vec3 N = normalize(fragNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 toEye = viewPos - fragPosition;
    float dist = length(toEye);
    vec3 V = toEye / max(dist, 0.0001);

    // Chão molhado: poças com ruído e normal levemente perturbada pela chuva.
    float wetMask = 0.0;
    if (wet > 0.0) {
        float puddle = hash(floor(fragPosition.xz * 0.35));
        float fine = hash(floor(fragPosition.xz * 2.0) + floor(time * 6.0));
        wetMask = wet * mix(0.55, 1.0, step(0.45, puddle));
        N = normalize(N + vec3(fine - 0.5, 0.0, hash(fragPosition.zx * 3.1 + time) - 0.5) * 0.04 * wet);
        albedo *= mix(1.0, 0.55, wetMask);
    }

    float hemi = 0.5 + 0.5 * N.y;
    vec3 light = ambientColor * mix(0.35, 1.0, hemi);
    light += moonColor * max(dot(N, -moonDir), 0.0);

    float shininess = mix(24.0, 220.0, wetMask);
    float specStrength = mix(0.15, 2.2, wetMask);
    vec3 spec = vec3(0.0);
    vec3 R = reflect(-V, N);
    for (int i = 0; i < MAX_LIGHTS; ++i) {
        if (i >= lightCount) break;
        vec3 L = lightPosR[i].xyz - fragPosition;
        float d = length(L);
        float r = lightPosR[i].w;
        if (d > r) continue;
        L /= d;
        float att = 1.0 - d / r;
        att = att * att * lightColI[i].w;
        float ndl = max((dot(N, L) + 0.15) / 1.15, 0.0);
        light += lightColI[i].rgb * ndl * att;
        vec3 H = normalize(L + V);
        spec += lightColI[i].rgb * pow(max(dot(N, H), 0.0), shininess) * specStrength * att;
        // Reflexo alongado das luzes no asfalto molhado.
        if (wetMask > 0.0) {
            vec2 a = normalize(R.xz + vec2(1e-4));
            vec2 b = normalize(L.xz + vec2(1e-4));
            float streak = pow(max(dot(a, b), 0.0), 160.0);
            spec += lightColI[i].rgb * streak * wetMask * att * 1.6;
        }
    }

    vec3 color = albedo * light + spec + albedo * emissive;

    // Reflexo do céu (fresnel) no chão molhado.
    if (wetMask > 0.0) {
        float fres = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        vec3 sky = mix(skyHorizon, skyTop, clamp(R.y, 0.0, 1.0));
        color += sky * fres * wetMask * 1.5;
    }

    // Curva de exposição suave para luzes fortes.
    color = color / (1.0 + max(color - 1.0, 0.0) * 0.5);

    // Névoa exponencial quadrática, mais fraca no alto (silhuetas dos prédios).
    float fog = 1.0 - exp(-pow(dist * fogDensity, 2.0));
    fog *= mix(1.0, 0.72, clamp(fragPosition.y / 90.0, 0.0, 1.0));
    color = mix(color, fogColor, clamp(fog, 0.0, 1.0));
    finalColor = vec4(color, tex.a);
}
)";

// ---------------------------------------------------------------------------
// Shader emissivo (letreiros, halos de luz): sem iluminação, com névoa.
// Os vértices já vêm em coordenadas do mundo (desenho em lote da rlgl).
// ---------------------------------------------------------------------------
const char* kGlowVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 fragPosition;
out vec2 fragTexCoord;
out vec4 fragColor;
void main() {
    fragPosition = vertexPosition;
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kGlowFs = R"(#version 330
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float boost;
uniform float additive;
out vec4 finalColor;
void main() {
    vec4 t = texture(texture0, fragTexCoord) * fragColor * colDiffuse;
    vec3 c = t.rgb * boost;
    float peak = max(max(c.r, c.g), c.b);
    c += vec3(max(peak - 1.0, 0.0) * 0.45);
    float d = length(viewPos - fragPosition);
    float fog = clamp(1.0 - exp(-pow(d * fogDensity * 0.7, 2.0)), 0.0, 1.0);
    if (additive > 0.5) {
        finalColor = vec4(c * (1.0 - fog), t.a);
    } else {
        finalColor = vec4(mix(c, fogColor, fog * 0.85), t.a);
    }
}
)";

Vector3 rgbToVec(const Rgb& c, float k = 1.0f) {
    return {static_cast<float>(c.r) / 255.0f * k, static_cast<float>(c.g) / 255.0f * k,
            static_cast<float>(c.b) / 255.0f * k};
}

Color toColor(const Rgb& c) { return Color{c.r, c.g, c.b, 255}; }

float hash1(float n) {
    const float s = std::sin(n * 12.9898f) * 43758.5453f;
    return s - std::floor(s);
}

constexpr int kRainDrops = 2600;
constexpr float kRainRadius = 22.0f;
constexpr float kRainHeight = 18.0f;

} // namespace

Environment::~Environment() { unload(); }

void Environment::load(const AmbienceDefs& ambiente) {
    unload();

    // Duas variantes: com recorte de alfa (folhas, cabelo) e opaca (mais
    // barata: mantém o early-z da GPU).
    const std::string cut = std::string("#version 330\n#define ALPHA_CUT\n") + kLitFsBody;
    const std::string opaco = std::string("#version 330\n") + kLitFsBody;
    lit_ = LoadShaderFromMemory(kLitVs, cut.c_str());
    opaque_ = LoadShaderFromMemory(kLitVs, opaco.c_str());
    glow_ = LoadShaderFromMemory(kGlowVs, kGlowFs);
    loaded_ = true;

    glowViewPos_ = GetShaderLocation(glow_, "viewPos");
    setAmbience(ambiente);
}

// [valduria] Troca céu, névoa, luzes e chuva sem recompilar os shaders: cada
// mundo tem o seu ambiente (mundos.json).
void Environment::setAmbience(const AmbienceDefs& ambiente) {
    if (!loaded_) return;
    amb_ = ambiente;
    fogColor_ = toColor(ambiente.nevoa);
    fogDensity_ = ambiente.densidadeNevoa;

    const Vector3 amb = rgbToVec(ambiente.luzAmbiente, ambiente.intensidadeAmbiente);
    const Vector3 lua = rgbToVec(ambiente.luzLua, ambiente.intensidadeLua);
    const Vector3 moonDir = Vector3Normalize(Vector3{0.35f, -0.8f, 0.45f});
    const Vector3 fog = rgbToVec(ambiente.nevoa);
    const Vector3 top = rgbToVec(ambiente.ceuTopo);
    const Vector3 hor = rgbToVec(ambiente.ceuHorizonte);
    setLit("ambientColor", &amb, SHADER_UNIFORM_VEC3);
    setLit("moonColor", &lua, SHADER_UNIFORM_VEC3);
    setLit("moonDir", &moonDir, SHADER_UNIFORM_VEC3);
    setLit("fogColor", &fog, SHADER_UNIFORM_VEC3);
    setLit("fogDensity", &fogDensity_, SHADER_UNIFORM_FLOAT);
    setLit("skyTop", &top, SHADER_UNIFORM_VEC3);
    setLit("skyHorizon", &hor, SHADER_UNIFORM_VEC3);
    setEmissive(0.0f);
    setWet(0.0f);

    SetShaderValue(glow_, GetShaderLocation(glow_, "fogColor"), &fog, SHADER_UNIFORM_VEC3);
    SetShaderValue(glow_, GetShaderLocation(glow_, "fogDensity"), &fogDensity_, SHADER_UNIFORM_FLOAT);
    const float boost = 1.6f;
    const float additive = 0.0f;
    SetShaderValue(glow_, GetShaderLocation(glow_, "boost"), &boost, SHADER_UNIFORM_FLOAT);
    SetShaderValue(glow_, GetShaderLocation(glow_, "additive"), &additive, SHADER_UNIFORM_FLOAT);

    // Gotas de chuva espalhadas num cilindro em volta da câmera.
    drops_.clear();
    const int n = static_cast<int>(static_cast<float>(kRainDrops) * std::max(0.0f, ambiente.chuva));
    for (int i = 0; i < n; ++i) {
        Drop d;
        d.pos = {static_cast<float>(GetRandomValue(-1000, 1000)) / 1000.0f * kRainRadius,
                 static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f * kRainHeight,
                 static_cast<float>(GetRandomValue(-1000, 1000)) / 1000.0f * kRainRadius};
        d.vel = 17.0f + static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f * 7.0f;
        drops_.push_back(d);
    }
}

void Environment::unload() {
    if (!loaded_) return;
    UnloadShader(lit_);
    UnloadShader(opaque_);
    UnloadShader(glow_);
    lit_ = Shader{};
    opaque_ = Shader{};
    glow_ = Shader{};
    loaded_ = false;
}

void Environment::setLit(const char* nome, const void* valor, int tipo, int n) {
    for (Shader s : {lit_, opaque_}) SetShaderValueV(s, GetShaderLocation(s, nome), valor, tipo, n);
}

void Environment::apply(Model& model) const {
    if (!loaded_) return;
    for (int i = 0; i < model.materialCount; ++i) model.materials[i].shader = lit_;
}

void Environment::pushDynamicLight(Vector3 pos, Color cor, float raio, float intensidade) {
    dynamic_.push_back({pos,
                        {static_cast<float>(cor.r) / 255.0f, static_cast<float>(cor.g) / 255.0f,
                         static_cast<float>(cor.b) / 255.0f},
                        raio, intensidade, 0.0f});
}

float Environment::flickerAt(float tempo, float fase, float tremor) {
    float k = 0.9f + 0.1f * std::sin(tempo * 2.3f + fase);
    if (tremor > 0.0f) {
        const float slot = std::floor(tempo * 11.0f + fase * 5.0f);
        if (hash1(slot + fase * 31.0f) < tremor * 0.3f) k *= 0.12f;
    }
    return k;
}

void Environment::update(float dt, const Camera3D& cam) {
    time_ += dt;
    // Gotas em coordenadas do mundo, recicladas num cilindro em volta da câmera.
    rainCenter_ = cam.position;
    const float wind = 2.5f;
    const float r2 = 2.0f * kRainRadius;
    for (Drop& d : drops_) {
        d.pos.y -= d.vel * dt;
        d.pos.x += wind * dt;
        if (d.pos.y < cam.position.y - kRainHeight * 0.5f) d.pos.y += kRainHeight;
        if (d.pos.y > cam.position.y + kRainHeight * 0.5f) d.pos.y -= kRainHeight;
        while (d.pos.x < cam.position.x - kRainRadius) d.pos.x += r2;
        while (d.pos.x > cam.position.x + kRainRadius) d.pos.x -= r2;
        while (d.pos.z < cam.position.z - kRainRadius) d.pos.z += r2;
        while (d.pos.z > cam.position.z + kRainRadius) d.pos.z -= r2;
    }
}

void Environment::setEmissive(float e) {
    if (!loaded_ || e == emissive_) return;
    emissive_ = e;
    setLit("emissive", &e, SHADER_UNIFORM_FLOAT);
}

void Environment::setWet(float w) {
    if (!loaded_ || w == wet_) return;
    wet_ = w;
    setLit("wet", &w, SHADER_UNIFORM_FLOAT);
}

void Environment::beginFrame(const Camera3D& cam, float tempo) {
    if (!loaded_) return;
    time_ = tempo;
    const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 foco = Vector3Add(cam.position, Vector3Scale(fwd, 10.0f));

    scratch_.clear();
    if (staticLights_) {
        for (const CityLight& l : *staticLights_) {
            const Vector3 p{l.pos.x, l.pos.y, l.pos.z};
            const float d = Vector3Distance(p, foco) - l.raio * 0.5f;
            if (d > 90.0f) continue;
            const float k = flickerAt(tempo, l.fase, l.tremor);
            scratch_.push_back({p, rgbToVec(l.cor), l.raio, l.intensidade * k, d});
        }
    }
    for (ActiveLight a : dynamic_) {
        a.dist = Vector3Distance(a.pos, foco) - a.raio;  // dinâmicas têm prioridade
        scratch_.push_back(a);
    }
    dynamic_.clear();

    const size_t n = std::min<size_t>(scratch_.size(), kMaxLights + 1);
    std::partial_sort(scratch_.begin(), scratch_.begin() + static_cast<std::ptrdiff_t>(n), scratch_.end(),
                      [](const ActiveLight& a, const ActiveLight& b) { return a.dist < b.dist; });
    // Some suavemente perto do limite para não "estalar" quando a lista muda.
    const float corte = scratch_.size() > kMaxLights ? scratch_[kMaxLights].dist : 1e9f;
    const float faixa = 8.0f;

    float pos[kMaxLights * 4] = {};
    float col[kMaxLights * 4] = {};
    const int count = static_cast<int>(std::min<size_t>(scratch_.size(), kMaxLights));
    for (int i = 0; i < count; ++i) {
        const ActiveLight& a = scratch_[static_cast<size_t>(i)];
        const float fade = Clamp((corte - a.dist) / faixa, 0.0f, 1.0f);
        pos[i * 4 + 0] = a.pos.x;
        pos[i * 4 + 1] = a.pos.y;
        pos[i * 4 + 2] = a.pos.z;
        pos[i * 4 + 3] = a.raio;
        col[i * 4 + 0] = a.cor.x;
        col[i * 4 + 1] = a.cor.y;
        col[i * 4 + 2] = a.cor.z;
        col[i * 4 + 3] = a.intensidade * fade;
    }
    setLit("viewPos", &cam.position, SHADER_UNIFORM_VEC3);
    setLit("lightCount", &count, SHADER_UNIFORM_INT);
    setLit("lightPosR", pos, SHADER_UNIFORM_VEC4, kMaxLights);
    setLit("lightColI", col, SHADER_UNIFORM_VEC4, kMaxLights);
    setLit("time", &tempo, SHADER_UNIFORM_FLOAT);
    SetShaderValue(glow_, glowViewPos_, &cam.position, SHADER_UNIFORM_VEC3);
}

void Environment::drawSky(const Camera3D& cam) const {
    const int w = GetScreenWidth();
    const int h = GetScreenHeight();
    Vector3 fwd = Vector3Subtract(cam.target, cam.position);
    fwd.y = 0.0f;
    if (Vector3Length(fwd) < 1e-4f) fwd = {0, 0, 1};
    fwd = Vector3Normalize(fwd);
    const Vector2 horizonte = GetWorldToScreen(Vector3Add(cam.position, Vector3Scale(fwd, 2000.0f)), cam);
    const int hy = static_cast<int>(Clamp(horizonte.y, -static_cast<float>(h), 2.0f * static_cast<float>(h)));

    const Color top = toColor(amb_.ceuTopo);
    const Color hor = toColor(amb_.ceuHorizonte);
    ClearBackground(fogColor_);
    if (hy > 0) DrawRectangleGradientV(0, 0, w, hy, top, hor);
    // Brilho da cidade refletido nas nuvens baixas.
    const int faixa = h / 3;
    const Color brilho{amb_.brilhoNuvens.r, amb_.brilhoNuvens.g, amb_.brilhoNuvens.b,
                       static_cast<unsigned char>(amb_.brilhoNuvensAlfa)};
    DrawRectangleGradientV(0, hy - faixa, w, faixa, Color{hor.r, hor.g, hor.b, 0}, brilho);
    DrawRectangleGradientV(0, hy, w, faixa / 2, brilho, Color{fogColor_.r, fogColor_.g, fogColor_.b, 0});
    if (amb_.estrelas > 0 || !amb_.luas.empty()) drawMoonsAndStars(cam);
    if (auroraOn_) drawAurora(cam, hy);
}

// [valduria] Estrelas e luas do céu: direções fixas no mundo (azimute e
// elevação do mundos.json), projetadas na tela. Só 2D, custo desprezível.
void Environment::drawMoonsAndStars(const Camera3D& cam) const {
    const int h = GetScreenHeight();
    const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    auto projetar = [&](float azimute, float elevacao, Vector2* out) {
        const float az = azimute * DEG2RAD;
        const float el = elevacao * DEG2RAD;
        const Vector3 dir{std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el)};
        if (Vector3DotProduct(dir, fwd) <= 0.05f) return false;  // atrás da câmera
        *out = GetWorldToScreen(Vector3Add(cam.position, Vector3Scale(dir, 2000.0f)), cam);
        return true;
    };
    const float escala = static_cast<float>(h) / 900.0f;
    for (int i = 0; i < amb_.estrelas; ++i) {
        const float az = hash1(static_cast<float>(i) * 1.37f + 0.5f) * 360.0f;
        const float el = 4.0f + hash1(static_cast<float>(i) * 2.11f + 7.0f) * 80.0f;
        Vector2 p;
        if (!projetar(az, el, &p)) continue;
        const float pisca = 0.55f + 0.45f * std::sin(time_ * (0.6f + hash1(static_cast<float>(i)) * 1.6f) + static_cast<float>(i));
        const float brilho = (0.35f + 0.65f * hash1(static_cast<float>(i) * 5.3f)) * pisca;
        DrawCircleV(p, (0.8f + 0.9f * hash1(static_cast<float>(i) * 3.7f)) * escala,
                    Color{230, 236, 255, static_cast<unsigned char>(Clamp(brilho * 230.0f, 0.0f, 255.0f))});
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (const MoonDef& m : amb_.luas) {
        Vector2 p;
        if (!projetar(m.azimute, m.elevacao, &p)) continue;
        const float r = m.tamanho * 0.5f * escala;
        const Color c = toColor(m.cor);
        // Halo e disco de cada lua; as manchas (mares) vêm depois, fora do blend aditivo.
        DrawCircleGradient(static_cast<int>(p.x), static_cast<int>(p.y), r * 2.6f, Color{c.r, c.g, c.b, 60}, Color{c.r, c.g, c.b, 0});
        DrawCircleV(p, r, Color{c.r, c.g, c.b, 235});
    }
    EndBlendMode();
    // Manchas escuras fora do blend aditivo (o aditivo não escurece).
    int n = 0;
    for (const MoonDef& m : amb_.luas) {
        Vector2 p;
        ++n;
        if (!projetar(m.azimute, m.elevacao, &p) || m.tamanho < 30.0f) continue;
        const float r = m.tamanho * 0.5f * escala;
        for (int k = 0; k < 4; ++k) {
            const float a = hash1(static_cast<float>(n) * 9.1f + static_cast<float>(k) * 2.9f) * 6.2832f;
            const float d = r * 0.55f * hash1(static_cast<float>(n) * 3.3f + static_cast<float>(k) * 5.1f);
            const float rr = r * (0.14f + 0.16f * hash1(static_cast<float>(n) + static_cast<float>(k) * 1.7f));
            DrawCircleV({p.x + std::cos(a) * d, p.y + std::sin(a) * d}, rr, Color{40, 50, 80, 70});
        }
    }
}

// [arcano] Cortinas de aurora ancoradas no azimute do mundo (acompanham a
// câmera ao girar), com faixa dourada tênue no horizonte. Só retângulos em
// degradê com blending aditivo: custo desprezível.
void Environment::drawAurora(const Camera3D& cam, int hy) const {
    const int w = GetScreenWidth();
    const int h = GetScreenHeight();
    const float aspecto = static_cast<float>(w) / static_cast<float>(std::max(1, h));
    const float tanV = std::tan(cam.fovy * DEG2RAD * 0.5f);
    const float tanH = tanV * aspecto;
    const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const float yaw = std::atan2(fwd.x, fwd.z);
    const float t = time_ * aurora_.velocidade;
    const std::vector<Rgb>& cores = aurora_.cores;
    const float k = Clamp(aurora_.intensidade, 0.0f, 2.0f);

    BeginBlendMode(BLEND_ADDITIVE);
    if (aurora_.douradoHorizonte > 0.0f) {
        const int fa = h / 7;
        const unsigned char a = static_cast<unsigned char>(Clamp(aurora_.douradoHorizonte, 0.0f, 1.0f) * 70.0f);
        DrawRectangleGradientV(0, hy - fa, w, fa, Color{255, 190, 90, 0}, Color{255, 190, 90, a});
    }
    constexpr int kColunas = 64;
    const float cw = static_cast<float>(w) / static_cast<float>(kColunas);
    for (int i = 0; i < kColunas; ++i) {
        const float xc = (static_cast<float>(i) + 0.5f) * cw;
        const float az = yaw + std::atan((xc / static_cast<float>(w) - 0.5f) * 2.0f * tanH);
        const float n1 = 0.5f + 0.5f * std::sin(az * 3.1f + t);
        const float n2 = 0.5f + 0.5f * std::sin(az * 7.3f - t * 1.7f + 1.3f);
        const float n3 = 0.5f + 0.5f * std::sin(az * 1.9f + t * 0.6f + 4.0f);
        const float cortina = Clamp((n1 * 0.65f + n2 * 0.35f - 0.35f) / 0.45f, 0.0f, 1.0f);
        if (cortina < 0.03f) continue;
        const float base = static_cast<float>(hy) - static_cast<float>(h) * (0.07f + 0.05f * n2);
        const float topo = base - static_cast<float>(h) * (0.14f + 0.26f * cortina * (0.6f + 0.4f * n3));
        // Cor entre as da lista, deslizando com n3.
        const float f = n3 * static_cast<float>(cores.size() - 1);
        const size_t i0 = std::min(static_cast<size_t>(f), cores.size() - 1);
        const size_t i1 = std::min(i0 + 1, cores.size() - 1);
        const float m = f - static_cast<float>(i0);
        auto mixc = [m](unsigned char a, unsigned char b) {
            return static_cast<unsigned char>(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * m);
        };
        const unsigned char r = mixc(cores[i0].r, cores[i1].r);
        const unsigned char g = mixc(cores[i0].g, cores[i1].g);
        const unsigned char b = mixc(cores[i0].b, cores[i1].b);
        const unsigned char a = static_cast<unsigned char>(Clamp(cortina * k * 85.0f, 0.0f, 200.0f));
        const int x0 = static_cast<int>(static_cast<float>(i) * cw);
        const int wi = static_cast<int>(cw) + 1;
        DrawRectangleGradientV(x0, static_cast<int>(topo), wi, static_cast<int>(base - topo), Color{r, g, b, 0},
                               Color{r, g, b, a});
        // Base mais viva e curta: o "fio" brilhante da cortina.
        DrawRectangleGradientV(x0, static_cast<int>(base) - h / 24, wi, h / 24, Color{r, g, b, 0},
                               Color{r, g, b, static_cast<unsigned char>(a / 2)});
    }
    EndBlendMode();
}

void Environment::drawRain(const Camera3D& cam) const {
    if (drops_.empty()) return;
    const float comprimento = 0.55f;
    rlBegin(RL_LINES);
    for (const Drop& d : drops_) {
        const Vector3& p = d.pos;
        if (p.y < 0.0f) continue;
        const float perto = 1.0f - Clamp(Vector3Distance(p, cam.position) / kRainRadius, 0.0f, 1.0f);
        const unsigned char a = static_cast<unsigned char>(40.0f + 90.0f * perto);
        rlColor4ub(170, 190, 230, a);
        rlVertex3f(p.x, p.y, p.z);
        rlColor4ub(170, 190, 230, 0);
        rlVertex3f(p.x - 0.07f, p.y + comprimento, p.z);
    }
    rlEnd();
}

} // namespace warlock::fe
