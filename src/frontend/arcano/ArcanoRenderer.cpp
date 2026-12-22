#include "arcano/ArcanoRenderer.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

// ---------------------------------------------------------------------------
// Shader do vórtice do portal (espiral animada). Os vértices já vêm no mundo.
// ---------------------------------------------------------------------------
const char* kPortalVs = R"(#version 330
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

const char* kPortalFs = R"(#version 330
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
uniform vec3 colorB;
uniform float time;
uniform float fase;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float fogDensity;
out vec4 finalColor;
void main() {
    vec2 p = fragTexCoord * 2.0 - 1.0;
    float r = length(p);
    if (r > 1.0) discard;
    float a = atan(p.y, p.x);
    float tw = time * 1.4 + fase;
    float breathe = 1.0 + 0.3 * sin(tw * 0.5);
    float arms = pow(0.5 + 0.5 * sin(a * 3.0 + (1.0 - r) * 9.0 * breathe - tw * 2.0), 1.5);
    float arms2 = 0.5 + 0.5 * sin(a * 5.0 - r * 14.0 + tw * 3.0);
    vec3 col = mix(fragColor.rgb, colorB, clamp(arms * 0.7 + arms2 * 0.3, 0.0, 1.0));
    float core = exp(-r * r * 10.0);
    col += vec3(core * 0.9);
    float edge = smoothstep(1.0, 0.78, r);
    float alpha = edge * (0.22 + 0.6 * arms + 0.3 * arms2 * (1.0 - r)) + core * 0.7;
    col *= 1.7;
    float d = length(viewPos - fragPosition);
    float fog = clamp(1.0 - exp(-pow(d * fogDensity * 0.7, 2.0)), 0.0, 1.0);
    finalColor = vec4(col * (1.0 - fog), clamp(alpha, 0.0, 1.0) * fragColor.a);
}
)";

Color toColor(const Rgb& c, unsigned char a = 255) { return Color{c.r, c.g, c.b, a}; }

Color withAlpha(Color c, float a) {
    c.a = static_cast<unsigned char>(Clamp(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

Color scaled(Color c, float k) {
    auto f = [k](unsigned char v) { return static_cast<unsigned char>(Clamp(static_cast<float>(v) * k, 0.0f, 255.0f)); };
    return Color{f(c.r), f(c.g), f(c.b), c.a};
}

// Quad no plano gerado por u e w (unitários), centrado em c, girado por ang.
void planeQuad(Vector3 c, Vector3 u, Vector3 w, float h, float ang, Color col, float u0 = 0.0f, float v0 = 0.0f,
               float u1 = 1.0f, float v1 = 1.0f) {
    const float ca = std::cos(ang);
    const float sa = std::sin(ang);
    const Vector3 U = Vector3Scale(Vector3Add(Vector3Scale(u, ca), Vector3Scale(w, sa)), h);
    const Vector3 W = Vector3Scale(Vector3Add(Vector3Scale(u, -sa), Vector3Scale(w, ca)), h);
    rlColor4ub(col.r, col.g, col.b, col.a);
    rlTexCoord2f(u0, v0);
    rlVertex3f(c.x - U.x - W.x, c.y - U.y - W.y, c.z - U.z - W.z);
    rlTexCoord2f(u0, v1);
    rlVertex3f(c.x - U.x + W.x, c.y - U.y + W.y, c.z - U.z + W.z);
    rlTexCoord2f(u1, v1);
    rlVertex3f(c.x + U.x + W.x, c.y + U.y + W.y, c.z + U.z + W.z);
    rlTexCoord2f(u1, v0);
    rlVertex3f(c.x + U.x - W.x, c.y + U.y - W.y, c.z + U.z - W.z);
}

// ---------------------------------------------------------------------------
// Malhas procedurais
// ---------------------------------------------------------------------------
struct MeshBuf {
    std::vector<float> v, n, t;
    std::vector<unsigned char> c;

    void vert(Vector3 p, Vector3 nn, Color col) {
        v.insert(v.end(), {p.x, p.y, p.z});
        n.insert(n.end(), {nn.x, nn.y, nn.z});
        t.insert(t.end(), {0.5f, 0.5f});
        c.insert(c.end(), {col.r, col.g, col.b, col.a});
    }

    // Triângulo com normal plana, voltado para fora do centro (origem).
    void tri(Vector3 a, Vector3 b, Vector3 d, Color ca, Color cb, Color cd) {
        Vector3 nn = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a));
        const Vector3 cen = Vector3Scale(Vector3Add(Vector3Add(a, b), d), 1.0f / 3.0f);
        if (Vector3DotProduct(nn, cen) < 0.0f) {
            std::swap(b, d);
            std::swap(cb, cd);
            nn = Vector3Negate(nn);
        }
        nn = Vector3Normalize(nn);
        vert(a, nn, ca);
        vert(b, nn, cb);
        vert(d, nn, cd);
    }

    Mesh build() const {
        Mesh m{};
        m.vertexCount = static_cast<int>(v.size() / 3);
        m.triangleCount = m.vertexCount / 3;
        m.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(v.size() * sizeof(float))));
        m.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(n.size() * sizeof(float))));
        m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(t.size() * sizeof(float))));
        m.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(c.size())));
        std::copy(v.begin(), v.end(), m.vertices);
        std::copy(n.begin(), n.end(), m.normals);
        std::copy(t.begin(), t.end(), m.texcoords);
        std::copy(c.begin(), c.end(), m.colors);
        UploadMesh(&m, false);
        return m;
    }
};

// Cristal facetado: bipirâmide hexagonal alongada com faixa central, 18 faces
// planas de brilhos diferentes e pontas mais claras. Altura total 1 m.
Mesh buildCrystal() {
    MeshBuf mb;
    constexpr int kLados = 6;
    const float yTopo = 0.55f, yA = 0.16f, yB = -0.12f, yBase = -0.45f;
    const float rA = 0.2f, rB = 0.22f;
    Vector3 anelA[kLados], anelB[kLados];
    for (int i = 0; i < kLados; ++i) {
        const float a = 6.2831853f * (static_cast<float>(i) + 0.3f * static_cast<float>(i % 2)) / kLados;
        anelA[i] = {std::cos(a) * rA, yA, std::sin(a) * rA};
        anelB[i] = {std::cos(a + 0.12f) * rB, yB, std::sin(a + 0.12f) * rB};
    }
    const Vector3 topo{0.0f, yTopo, 0.0f};
    const Vector3 base{0.0f, yBase, 0.0f};
    auto tom = [](int face, float k) {
        const float h = std::sin(static_cast<float>(face) * 12.9898f) * 43758.5453f;
        const float f = h - std::floor(h);
        const float b = (0.72f + 0.28f * f) * k;
        const unsigned char v = static_cast<unsigned char>(Clamp(b, 0.0f, 1.0f) * 255.0f);
        return Color{v, v, v, 255};
    };
    int face = 0;
    for (int i = 0; i < kLados; ++i) {
        const int j = (i + 1) % kLados;
        const Color claro = tom(face, 1.0f);
        mb.tri(topo, anelA[i], anelA[j], WHITE, claro, claro);
        ++face;
        const Color m1 = tom(face, 0.95f), m2 = tom(face + 1, 0.9f);
        mb.tri(anelA[i], anelB[i], anelB[j], m1, m1, m1);
        mb.tri(anelA[i], anelB[j], anelA[j], m2, m2, m2);
        face += 2;
        const Color esc = tom(face, 0.85f);
        mb.tri(base, anelB[j], anelB[i], Color{235, 235, 235, 255}, esc, esc);
        ++face;
    }
    return mb.build();
}

// Toro no plano XY (eixo Z), raio maior 1, tubo `fino`.
Mesh buildTorus(float fino, int seg, int lados) {
    MeshBuf mb;
    auto ponto = [&](int i, int j, Vector3* nn) {
        const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(seg);
        const float b = 6.2831853f * static_cast<float>(j) / static_cast<float>(lados);
        const Vector3 dir{std::cos(a), std::sin(a), 0.0f};
        const Vector3 n = Vector3Add(Vector3Scale(dir, std::cos(b)), Vector3{0.0f, 0.0f, std::sin(b)});
        *nn = n;
        return Vector3Add(dir, Vector3Scale(n, fino));
    };
    for (int i = 0; i < seg; ++i) {
        for (int j = 0; j < lados; ++j) {
            Vector3 n00, n10, n11, n01;
            const Vector3 p00 = ponto(i, j, &n00);
            const Vector3 p10 = ponto(i + 1, j, &n10);
            const Vector3 p11 = ponto(i + 1, j + 1, &n11);
            const Vector3 p01 = ponto(i, j + 1, &n01);
            mb.vert(p00, n00, WHITE);
            mb.vert(p10, n10, WHITE);
            mb.vert(p11, n11, WHITE);
            mb.vert(p00, n00, WHITE);
            mb.vert(p11, n11, WHITE);
            mb.vert(p01, n01, WHITE);
        }
    }
    return mb.build();
}

Matrix modelMatrix(float escala, Vector3 euler, Vector3 pos) {
    return MatrixMultiply(MatrixMultiply(MatrixScale(escala, escala, escala), MatrixRotateXYZ(euler)),
                          MatrixTranslate(pos.x, pos.y, pos.z));
}

float pulse(float t, float fase, float vel = 1.6f) { return 0.78f + 0.22f * std::sin(t * vel + fase); }

// [fendas] mistura de duas cores (k = 0 devolve a, 1 devolve b).
Color mixColor(Color a, Color b, float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    auto m = [k](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k);
    };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), a.a};
}

} // namespace

ArcanoRenderer::~ArcanoRenderer() { unload(); }

float ArcanoRenderer::rand01() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return static_cast<float>((rng_ >> 8) & 0xFFFFu) / 65536.0f;
}

void ArcanoRenderer::load(const CityLayout& city, const ArcanoDefs& defs, uint64_t seed, Environment& env,
                          const std::vector<Portal>& extras) {
    unload();
    if (!defs.ativo) return;
    city_ = &city;
    defs_ = defs;
    layout_ = generateArcano(city, defs, seed);
    layout_.portais.insert(layout_.portais.end(), extras.begin(), extras.end());
    tex_.build(defs.glifosNoAtlas, seed ^ defs.seedExtra);
    particles_.init(defs.desempenho.maxParticulas);
    cristalMesh_ = buildCrystal();
    toroMesh_ = buildTorus(0.055f, 56, 10);
    material_ = LoadMaterialDefault();
    material_.shader = env.litShader();

    portalShader_ = LoadShaderFromMemory(kPortalVs, kPortalFs);
    locPortalB_ = GetShaderLocation(portalShader_, "colorB");
    locPortalTime_ = GetShaderLocation(portalShader_, "time");
    locPortalFase_ = GetShaderLocation(portalShader_, "fase");
    locPortalView_ = GetShaderLocation(portalShader_, "viewPos");
    const Color fc = env.fogColor();
    const Vector3 fog{static_cast<float>(fc.r) / 255.0f, static_cast<float>(fc.g) / 255.0f,
                      static_cast<float>(fc.b) / 255.0f};
    const float dens = env.fogDensity();
    SetShaderValue(portalShader_, GetShaderLocation(portalShader_, "fogColor"), &fog, SHADER_UNIFORM_VEC3);
    SetShaderValue(portalShader_, GetShaderLocation(portalShader_, "fogDensity"), &dens, SHADER_UNIFORM_FLOAT);
    loaded_ = true;
}

void ArcanoRenderer::unload() {
    if (!loaded_) return;
    tex_.unload();
    UnloadMesh(cristalMesh_);
    UnloadMesh(toroMesh_);
    // O shader do material pertence ao Environment.
    material_.shader = Shader{};
    UnloadShader(portalShader_);
    portalShader_ = Shader{};
    layout_ = ArcanoLayout{};
    particles_.clear();
    auras_.clear();
    cast_ = Cast{};
    loaded_ = false;
}

ArcanoRenderer::View ArcanoRenderer::makeView(const Camera3D& cam) const {
    View v;
    v.pos = cam.position;
    v.fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    v.right = Vector3Normalize(Vector3CrossProduct(v.fwd, cam.up));
    v.up = Vector3CrossProduct(v.right, v.fwd);
    return v;
}

// 0 fora do alcance (ou atrás da câmera), 1 perto; some suavemente na borda.
float ArcanoRenderer::fadeDist(const Vector3& p, const View& v, float distMax, float margem) const {
    const Vector3 d = Vector3Subtract(p, v.pos);
    if (Vector3DotProduct(d, v.fwd) < -margem) return 0.0f;
    const float dist = Vector3Length(d);
    if (dist >= distMax) return 0.0f;
    return Clamp((distMax - dist) / (distMax * 0.2f), 0.0f, 1.0f);
}

void ArcanoRenderer::beginCast(Vector3 pos, Color a, Color b) {
    if (!loaded_) return;
    cast_.existe = true;
    cast_.ativo = true;
    cast_.idade = 0.0f;
    cast_.saida = 0.0f;
    cast_.pos = pos;
    cast_.a = a;
    cast_.b = b;
    cast_.acumulador = 0.0f;
    particles_.burst(Vector3{pos.x, pos.y + 0.1f, pos.z}, defs_.interacao.particulas, a, b, 3.4f, 3.6f);
}

void ArcanoRenderer::endCast() {
    if (cast_.existe) cast_.ativo = false;
}

float ArcanoRenderer::densidadeVagalumes(const Vector3& p, Color* cor) {
    if (!city_) return 0.0f;
    const District* d = city_->districtAt(Vec3{p.x, 0.0f, p.z});
    if (!d) return 0.0f;
    const ArcanoDistrict* a = defs_.find(d->id);
    if (!a || a->vagalumes <= 0.0f) return 0.0f;
    const Rgb& c = a->paleta[static_cast<size_t>(rand01() * static_cast<float>(a->paleta.size())) % a->paleta.size()];
    *cor = toColor(c);
    return a->vagalumes;
}

void ArcanoRenderer::update(float dt, const Camera3D& cam, float tempo) {
    if (!loaded_) return;
    tempo_ = tempo;
    camAtual_ = cam;
    const View v = makeView(cam);
    using P = ArcaneParticles::Particle;
    using K = ArcaneParticles::Kind;

    // Vagalumes mágicos: nascem em volta da câmera, mais no bosque.
    acumVagalume_ += dt * 70.0f;
    while (acumVagalume_ >= 1.0f) {
        acumVagalume_ -= 1.0f;
        const float ang = rand01() * 6.2831853f;
        const float r = 2.0f + 26.0f * std::sqrt(rand01());
        P p;
        p.pos = {cam.position.x + std::cos(ang) * r, 0.4f + rand01() * 3.4f, cam.position.z + std::sin(ang) * r};
        Color cor{};
        if (rand01() > densidadeVagalumes(p.pos, &cor)) continue;
        p.cor = cor;
        p.vel = {(rand01() - 0.5f) * 0.4f, (rand01() - 0.5f) * 0.2f, (rand01() - 0.5f) * 0.4f};
        p.vidaTotal = p.vida = 5.0f + rand01() * 5.0f;
        p.tamanho = 0.06f + rand01() * 0.07f;
        p.fase = rand01() * 6.28f;
        p.tipo = K::Vagalume;
        particles_.spawn(p);
    }

    // Poeira brilhante em volta de cristais e faíscas soltas dos portais.
    const float dMax = 48.0f;
    for (const Crystal& k : layout_.cristais) {
        const Vector3 c{k.pos.x, k.pos.y, k.pos.z};
        if (fadeDist(c, v, dMax) <= 0.0f) continue;
        const ArcanoDistrict* a = defs_.find(city_->distritos[static_cast<size_t>(k.distrito)].id);
        const float taxa = 7.0f * (a ? a->poeira : 0.5f);
        if (rand01() > dt * taxa) continue;
        P p;
        const float ang = rand01() * 6.2831853f;
        const float r = 0.3f + rand01() * 0.7f;
        p.pos = {c.x + std::cos(ang) * r, c.y + (rand01() - 0.5f) * 1.0f, c.z + std::sin(ang) * r};
        p.vel = {(rand01() - 0.5f) * 0.15f, 0.12f + rand01() * 0.2f, (rand01() - 0.5f) * 0.15f};
        p.cor = scaled(toColor(k.cor), 1.15f);
        p.vidaTotal = p.vida = 1.6f + rand01() * 1.6f;
        p.tamanho = 0.025f + rand01() * 0.035f;
        p.fase = rand01() * 6.28f;
        p.tipo = K::Poeira;
        particles_.spawn(p);
    }
    for (const Portal& po : layout_.portais) {
        const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
        if (fadeDist(c, v, 70.0f, po.raio) <= 0.0f) continue;
        const Vector3 dir{std::sin(po.yaw), 0.0f, std::cos(po.yaw)};
        const Vector3 dirR{std::cos(po.yaw), 0.0f, -std::sin(po.yaw)};
        float emite = dt * 26.0f;
        while (emite > 0.0f) {
            if (rand01() < emite) {
                const float a = rand01() * 6.2831853f;
                const Vector3 radial = Vector3Add(Vector3Scale(dirR, std::cos(a)), Vector3{0.0f, std::sin(a), 0.0f});
                const Vector3 tang = Vector3Add(Vector3Scale(dirR, -std::sin(a)), Vector3{0.0f, std::cos(a), 0.0f});
                P p;
                p.pos = Vector3Add(c, Vector3Scale(radial, po.raio));
                p.vel = Vector3Add(Vector3Scale(tang, 0.9f),
                                   Vector3Add(Vector3Scale(radial, 0.35f), Vector3Scale(dir, (rand01() - 0.5f) * 0.4f)));
                p.cor = rand01() < 0.5f ? toColor(po.corA) : toColor(po.corB);
                p.vidaTotal = p.vida = 0.8f + rand01() * 0.9f;
                p.tamanho = 0.04f + rand01() * 0.05f;
                p.fase = rand01() * 6.28f;
                p.tipo = K::Faisca;
                particles_.spawn(p);
            }
            emite -= 1.0f;
        }
    }

    // Auras de NPC: motes subindo em volta do corpo.
    for (const AuraSource& s : auras_) {
        if (fadeDist(s.pos, v, defs_.aura.distanciaMax, 1.5f) <= 0.0f) continue;
        float emite = dt * 30.0f * defs_.aura.intensidade;
        while (emite > 0.0f) {
            if (rand01() < emite) {
                const float a = rand01() * 6.2831853f;
                const float r = defs_.aura.raio * (0.45f + 0.55f * rand01());
                P p;
                p.pos = {s.pos.x + std::cos(a) * r, s.pos.y + rand01() * s.altura * 0.9f, s.pos.z + std::sin(a) * r};
                p.vel = {-std::sin(a) * 0.25f, 0.35f + rand01() * 0.3f, std::cos(a) * 0.25f};
                p.cor = rand01() < 0.25f ? Color{255, 220, 140, 255} : s.cor;
                p.vidaTotal = p.vida = 1.3f + rand01() * 1.0f;
                p.tamanho = 0.025f + rand01() * 0.04f;
                p.fase = rand01() * 6.28f;
                p.tipo = K::Aura;
                particles_.spawn(p);
            }
            emite -= 1.0f;
        }
    }

    // Conjuração do diálogo: espirais de luz subindo do círculo.
    if (cast_.existe) {
        cast_.idade += dt;
        if (!cast_.ativo) cast_.saida += dt;
        if (!cast_.ativo && cast_.saida >= defs_.interacao.fadeSaida) {
            cast_.existe = false;
        } else if (cast_.ativo) {
            const float taxa = cast_.idade < defs_.interacao.duracaoSurto ? 110.0f : 22.0f;
            cast_.acumulador += dt * taxa;
            while (cast_.acumulador >= 1.0f) {
                cast_.acumulador -= 1.0f;
                P p;
                p.tipo = K::Espiral;
                p.cx = cast_.pos.x;
                p.cz = cast_.pos.z;
                p.ang = rand01() * 6.2831853f;
                p.raio = defs_.interacao.raio * (0.5f + 0.5f * rand01());
                p.velAng = (rand01() < 0.5f ? 1.0f : -1.0f) * (2.2f + rand01() * 1.6f);
                p.pos = {p.cx + std::cos(p.ang) * p.raio, cast_.pos.y + 0.05f, p.cz + std::sin(p.ang) * p.raio};
                p.vel = {-0.28f, 0.9f + rand01() * 1.5f, 0.0f};
                p.cor = rand01() < 0.5f ? cast_.a : cast_.b;
                p.vidaTotal = p.vida = 1.2f + rand01() * 0.9f;
                p.tamanho = 0.045f + rand01() * 0.05f;
                p.fase = rand01() * 6.28f;
                particles_.spawn(p);
            }
        }
    }

    particles_.update(dt);
    stats_.particulas = particles_.vivas();
}

// ---------------------------------------------------------------------------
// Luzes dinâmicas
// ---------------------------------------------------------------------------
void ArcanoRenderer::pushLights(Environment& env, const Camera3D& cam, float tempo) {
    stats_.luzes = 0;
    if (!loaded_) return;
    struct Cand {
        Vector3 pos;
        Color cor;
        float raio, inten, score;
    };
    static std::vector<Cand> cands;
    cands.clear();
    const View v = makeView(cam);
    const Vector3 foco = Vector3Add(cam.position, Vector3Scale(v.fwd, 10.0f));
    auto add = [&](Vector3 p, Color c, float raio, float inten) {
        const float d = Vector3Distance(p, foco) - raio;
        if (d > 70.0f) return;
        cands.push_back({p, c, raio, inten, d});
    };
    for (const Crystal& k : layout_.cristais) {
        add({k.pos.x, k.pos.y, k.pos.z}, toColor(k.cor), 7.5f, 1.15f * pulse(tempo, k.fase, 1.9f));
    }
    for (size_t i = 0; i < layout_.portais.size(); ++i) {
        const Portal& p = layout_.portais[i];
        const PortalAlert* al = alertaDe(i);  // [fendas] portal instável: luz maior, mais forte e na cor da fenda
        const float k = al ? al->intensidade : 0.0f;
        const Color cor = al ? mixColor(toColor(p.corA), al->cor, 0.8f) : toColor(p.corA);
        add({p.pos.x, p.pos.y, p.pos.z}, cor, 15.0f + 10.0f * k,
            (1.8f + 2.4f * k) * pulse(tempo, p.fase, 2.3f + 5.0f * k));
    }
    if (cast_.existe) {
        const float k = cast_.ativo ? 1.0f : 1.0f - cast_.saida / std::max(0.01f, defs_.interacao.fadeSaida);
        add({cast_.pos.x, cast_.pos.y + 1.2f, cast_.pos.z}, cast_.a, 10.0f, 2.0f * k * pulse(tempo, 0.0f, 3.0f));
    }
    const size_t n = std::min<size_t>(cands.size(), static_cast<size_t>(defs_.desempenho.maxLuzes));
    std::partial_sort(cands.begin(), cands.begin() + static_cast<std::ptrdiff_t>(n), cands.end(),
                      [](const Cand& a, const Cand& b) { return a.score < b.score; });
    for (size_t i = 0; i < n; ++i) env.pushDynamicLight(cands[i].pos, cands[i].cor, cands[i].raio, cands[i].inten);
    stats_.luzes = static_cast<int>(n);
}

// ---------------------------------------------------------------------------
// Passe sólido: cristais e anéis dos portais com o shader iluminado
// ---------------------------------------------------------------------------
void ArcanoRenderer::drawSolid(const Camera3D& cam, Environment& env, float tempo) {
    stats_.cristais = 0;
    stats_.portais = 0;
    if (!loaded_) return;
    const View v = makeView(cam);
    env.setWet(0.0f);
    env.setEmissive(1.25f);
    Color& tinta = material_.maps[MATERIAL_MAP_DIFFUSE].color;

    for (const Crystal& k : layout_.cristais) {
        const Vector3 c{k.pos.x, k.pos.y, k.pos.z};
        if (fadeDist(c, v, defs_.desempenho.distCristais, 2.0f) <= 0.0f) continue;
        ++stats_.cristais;
        tinta = toColor(k.cor);
        const float s = k.escala * 1.1f;
        const float bob = std::sin(tempo * 1.3f + k.fase) * 0.12f * k.escala;
        const Vector3 centro{c.x, c.y + bob, c.z};
        const float giro = tempo * k.giro + k.fase;
        DrawMesh(cristalMesh_, material_,
                 modelMatrix(s, {0.14f * std::sin(tempo * 0.9f + k.fase), giro, 0.0f}, centro));
        // Três lascas orbitando.
        for (int i = 0; i < 3; ++i) {
            const float a = giro * 0.8f + static_cast<float>(i) * 2.0944f;
            const float r = 0.5f * s;
            const Vector3 p{centro.x + std::cos(a) * r,
                            centro.y + std::sin(tempo * 1.7f + static_cast<float>(i) * 2.0f + k.fase) * 0.18f * s,
                            centro.z + std::sin(a) * r};
            DrawMesh(cristalMesh_, material_, modelMatrix(0.26f * s, {0.4f, -a * 2.0f, 0.3f}, p));
        }
    }

    env.setEmissive(1.9f);
    rlDisableBackfaceCulling();
    for (size_t i = 0; i < layout_.portais.size(); ++i) {
        const Portal& po = layout_.portais[i];
        const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
        if (fadeDist(c, v, defs_.desempenho.distPortais, po.raio) <= 0.0f) continue;
        ++stats_.portais;
        const PortalAlert* al = alertaDe(i);  // [fendas] anel na cor da fenda, pulsando mais rápido
        const float k = al ? al->intensidade : 0.0f;
        const Color base = al ? mixColor(toColor(po.corA), al->cor, 0.85f * k) : toColor(po.corA);
        tinta = scaled(base, pulse(tempo, po.fase, 2.0f + 6.0f * k) * (1.05f + 0.5f * k));
        DrawMesh(toroMesh_, material_, modelMatrix(po.raio * (1.0f + 0.06f * k * std::sin(tempo * 9.0f)), {0.0f, po.yaw, 0.0f}, c));
    }
    rlEnableBackfaceCulling();
    // Oito cristais pequenos no aro de cada portal.
    env.setEmissive(1.4f);
    for (const Portal& po : layout_.portais) {
        const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
        if (fadeDist(c, v, defs_.desempenho.distPortais * 0.7f, po.raio) <= 0.0f) continue;
        const Vector3 dr{std::cos(po.yaw), 0.0f, -std::sin(po.yaw)};
        tinta = toColor(po.corB);
        for (int i = 0; i < 8; ++i) {
            const float a = 0.7854f * static_cast<float>(i) + tempo * 0.25f;
            const Vector3 p{c.x + dr.x * std::cos(a) * po.raio, c.y + std::sin(a) * po.raio,
                            c.z + dr.z * std::cos(a) * po.raio};
            DrawMesh(cristalMesh_, material_,
                     modelMatrix(0.3f, {0.0f, tempo * 0.9f + static_cast<float>(i), 0.0f}, p));
        }
    }
    env.setEmissive(0.0f);
    tinta = WHITE;
}

// ---------------------------------------------------------------------------
// Passe de brilho (aditivo)
// ---------------------------------------------------------------------------
void ArcanoRenderer::drawRunePass(const View& v, float tempo) {
    runesDraw_.clear();
    for (const RuneCircle& r : layout_.runas) {
        const Vector3 c{r.pos.x, r.pos.y, r.pos.z};
        const float f = fadeDist(c, v, defs_.desempenho.distRunas, r.raio);
        if (f <= 0.0f) continue;
        runesDraw_.push_back({c, r.raio, tempo * r.velocidade + r.fase, r.variante, toColor(r.cor), toColor(r.cor2),
                              f * pulse(tempo, r.fase)});
    }
    stats_.runas = static_cast<int>(runesDraw_.size());
    // Círculos pequenos sob NPCs com aura.
    for (const AuraSource& s : auras_) {
        const float f = fadeDist(s.pos, v, defs_.aura.distanciaMax, 1.0f);
        if (f <= 0.0f) continue;
        runesDraw_.push_back({{s.pos.x, s.pos.y + 0.04f, s.pos.z}, defs_.aura.raio * 1.15f, tempo * 0.7f, 1, s.cor,
                              Color{255, 220, 140, 255}, f * 0.8f * pulse(tempo, s.pos.x)});
    }
    // Círculo de conjuração do diálogo.
    if (cast_.existe) {
        const float cresce = Clamp(cast_.idade / 0.7f, 0.0f, 1.0f);
        const float ease = 1.0f - std::pow(1.0f - cresce, 3.0f);
        const float alfa = cast_.ativo ? 1.0f : 1.0f - cast_.saida / std::max(0.01f, defs_.interacao.fadeSaida);
        runesDraw_.push_back({{cast_.pos.x, cast_.pos.y + 0.05f, cast_.pos.z}, defs_.interacao.raio * ease,
                              tempo * 0.9f, 0, cast_.a, cast_.b, alfa * (0.9f + 0.1f * std::sin(tempo * 4.0f))});
    }
    if (runesDraw_.empty()) return;

    const Vector3 ex{1.0f, 0.0f, 0.0f}, ez{0.0f, 0.0f, 1.0f};
    // 1) brilho suave sob cada círculo
    rlSetTexture(tex_.ponto.id);
    rlBegin(RL_QUADS);
    for (const RuneDraw& r : runesDraw_) {
        planeQuad(r.c, ex, ez, r.raio * 1.2f, 0.0f, withAlpha(r.c1, r.alfa * 0.28f));
    }
    rlEnd();
    // 2) anel externo (um lote por variante) e 3) estrela interna girando ao contrário
    for (int var = 0; var < ArcanoTextures::kVariantes; ++var) {
        rlSetTexture(tex_.anelExterno[var].id);
        rlBegin(RL_QUADS);
        for (const RuneDraw& r : runesDraw_) {
            if (r.variante == var) planeQuad(r.c, ex, ez, r.raio, r.ang, withAlpha(r.c1, r.alfa));
        }
        rlEnd();
        rlSetTexture(tex_.anelInterno[var].id);
        rlBegin(RL_QUADS);
        for (const RuneDraw& r : runesDraw_) {
            if (r.variante == var) planeQuad(r.c, ex, ez, r.raio * 0.62f, -r.ang * 1.7f, withAlpha(r.c2, r.alfa));
        }
        rlEnd();
    }
}

void ArcanoRenderer::drawGlyphPass(const View& v, float tempo) {
    stats_.glifos = 0;
    const float pad = 0.004f;
    const float cw = 1.0f / static_cast<float>(ArcanoTextures::kCols);
    const float ch = 1.0f / static_cast<float>(ArcanoTextures::kRows);
    auto cell = [&](int g, float* u0, float* v0, float* u1, float* v1) {
        const int cx = g % ArcanoTextures::kCols;
        const int cy = g / ArcanoTextures::kCols;
        *u0 = static_cast<float>(cx) * cw + pad;
        *v0 = static_cast<float>(cy) * ch + pad;
        *u1 = static_cast<float>(cx + 1) * cw - pad;
        *v1 = static_cast<float>(cy + 1) * ch - pad;
    };
    const int nAtlas = std::max(1, defs_.glifosNoAtlas);
    rlSetTexture(tex_.atlas.id);
    rlBegin(RL_QUADS);
    for (const FloatingGlyph& g : layout_.glifos) {
        const Vector3 c{g.pos.x, g.pos.y + std::sin(tempo * 0.9f + g.fase) * 0.08f, g.pos.z};
        const float f = fadeDist(c, v, defs_.desempenho.distGlifos, 1.0f);
        if (f <= 0.0f) continue;
        ++stats_.glifos;
        // Cintilação: pulsa devagar e falha de vez em quando, como holograma.
        float a = 0.55f + 0.45f * std::sin(tempo * 1.7f + g.fase);
        if (std::sin(tempo * 13.0f + g.fase * 7.0f) > 0.985f) a *= 0.2f;
        float u0, v0, u1, v1;
        cell(g.glifo, &u0, &v0, &u1, &v1);
        const Vector3 dir{g.normal.z, 0.0f, -g.normal.x};
        planeQuad(c, dir, {0.0f, 1.0f, 0.0f}, g.tamanho * 0.5f, 0.0f, withAlpha(toColor(g.cor), a * f), u0, v0, u1, v1);
    }
    // Glifos orbitando NPCs com aura.
    int idx = 0;
    for (const AuraSource& s : auras_) {
        ++idx;
        const float f = fadeDist(s.pos, v, defs_.aura.distanciaMax, 1.0f);
        if (f <= 0.0f) continue;
        for (int i = 0; i < 3; ++i) {
            const float a = tempo * 1.1f + static_cast<float>(i) * 2.0944f + static_cast<float>(idx);
            const float r = defs_.aura.raio * 0.9f;
            const Vector3 c{s.pos.x + std::cos(a) * r,
                            s.pos.y + s.altura * (0.3f + 0.25f * static_cast<float>(i)) +
                                std::sin(tempo * 1.6f + static_cast<float>(i)) * 0.06f,
                            s.pos.z + std::sin(a) * r};
            float u0, v0, u1, v1;
            cell((idx * 5 + i * 7) % nAtlas, &u0, &v0, &u1, &v1);
            const float al = f * (0.7f + 0.3f * std::sin(tempo * 2.5f + static_cast<float>(i)));
            planeQuad(c, v.right, v.up, 0.12f, 0.0f, withAlpha(s.cor, al), u0, v0, u1, v1);
        }
        ++stats_.glifos;
    }
    // Glifos subindo em volta do círculo de conjuração.
    if (cast_.existe) {
        const float alfa = cast_.ativo ? 1.0f : 1.0f - cast_.saida / std::max(0.01f, defs_.interacao.fadeSaida);
        for (int i = 0; i < 6; ++i) {
            const float a = tempo * 0.9f + static_cast<float>(i) * 1.0472f;
            const float r = defs_.interacao.raio * 0.85f;
            const float subida = std::fmod(tempo * 0.5f + static_cast<float>(i) * 0.17f, 1.0f);
            const Vector3 c{cast_.pos.x + std::cos(a) * r, cast_.pos.y + 0.4f + subida * 1.9f,
                            cast_.pos.z + std::sin(a) * r};
            float u0, v0, u1, v1;
            cell((i * 5 + 3) % nAtlas, &u0, &v0, &u1, &v1);
            const float al = alfa * (1.0f - subida) * Clamp(cast_.idade * 2.0f, 0.0f, 1.0f);
            planeQuad(c, v.right, v.up, 0.2f, 0.0f, withAlpha(i % 2 ? cast_.a : cast_.b, al), u0, v0, u1, v1);
        }
    }
    rlEnd();
}

void ArcanoRenderer::drawBillboards(const View& v, float tempo) {
    rlSetTexture(tex_.ponto.id);
    rlBegin(RL_QUADS);
    for (const Crystal& k : layout_.cristais) {
        const Vector3 c{k.pos.x, k.pos.y, k.pos.z};
        const float f = fadeDist(c, v, defs_.desempenho.distCristais, 2.0f);
        if (f <= 0.0f) continue;
        planeQuad(c, v.right, v.up, k.escala * 1.1f, 0.0f,
                  withAlpha(toColor(k.cor), 0.5f * f * pulse(tempo, k.fase, 1.9f)));
    }
    for (size_t i = 0; i < layout_.portais.size(); ++i) {
        const Portal& po = layout_.portais[i];
        const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
        const float f = fadeDist(c, v, defs_.desempenho.distPortais, po.raio);
        if (f <= 0.0f) continue;
        const PortalAlert* al = alertaDe(i);  // [fendas] halo maior e na cor da fenda
        const float k = al ? al->intensidade : 0.0f;
        const Color base = al ? mixColor(toColor(po.corA), al->cor, 0.85f * k) : toColor(po.corA);
        planeQuad(c, v.right, v.up, po.raio * (2.0f + 1.4f * k), 0.0f,
                  withAlpha(base, (0.3f + 0.25f * k) * f * pulse(tempo, po.fase, 2.3f + 6.0f * k)));
    }
    rlEnd();
    // Coroa de runas girando no plano de cada portal.
    for (int var = 0; var < ArcanoTextures::kVariantes; ++var) {
        rlSetTexture(tex_.anelExterno[var].id);
        rlBegin(RL_QUADS);
        int i = 0;
        for (const Portal& po : layout_.portais) {
            if ((i++ % ArcanoTextures::kVariantes) != var) continue;
            const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
            const float f = fadeDist(c, v, defs_.desempenho.distPortais, po.raio);
            if (f <= 0.0f) continue;
            const Vector3 dr{std::cos(po.yaw), 0.0f, -std::sin(po.yaw)};
            planeQuad(c, dr, {0.0f, 1.0f, 0.0f}, po.raio * 1.45f, tempo * 0.45f + po.fase,
                      withAlpha(toColor(po.corB), 0.85f * f));
        }
        rlEnd();
    }
}

const ArcanoRenderer::PortalAlert* ArcanoRenderer::alertaDe(size_t portal) const {
    for (const PortalAlert& a : alertas_) {
        if (a.portal == static_cast<int>(portal) && a.intensidade > 0.0f) return &a;
    }
    return nullptr;
}

void ArcanoRenderer::drawPortalVortex(const View& v, Environment& env, float tempo) {
    (void)env;
    BeginShaderMode(portalShader_);
    SetShaderValue(portalShader_, locPortalView_, &v.pos, SHADER_UNIFORM_VEC3);
    SetShaderValue(portalShader_, locPortalTime_, &tempo, SHADER_UNIFORM_FLOAT);
    for (size_t i = 0; i < layout_.portais.size(); ++i) {
        const Portal& po = layout_.portais[i];
        const Vector3 c{po.pos.x, po.pos.y, po.pos.z};
        const float f = fadeDist(c, v, defs_.desempenho.distPortais, po.raio);
        if (f <= 0.0f) continue;
        const PortalAlert* al = alertaDe(i);  // [fendas] vórtice na cor da fenda
        const Color cb = al ? mixColor(toColor(po.corB), al->cor, 0.9f * al->intensidade) : toColor(po.corB);
        const Vector3 b{static_cast<float>(cb.r) / 255.0f, static_cast<float>(cb.g) / 255.0f,
                        static_cast<float>(cb.b) / 255.0f};
        SetShaderValue(portalShader_, locPortalB_, &b, SHADER_UNIFORM_VEC3);
        SetShaderValue(portalShader_, locPortalFase_, &po.fase, SHADER_UNIFORM_FLOAT);
        const Vector3 dr{std::cos(po.yaw), 0.0f, -std::sin(po.yaw)};
        rlSetTexture(0);
        rlBegin(RL_QUADS);
        planeQuad(c, dr, {0.0f, 1.0f, 0.0f}, po.raio * 0.96f, 0.0f,
                  withAlpha(al ? mixColor(toColor(po.corA), al->cor, 0.85f * al->intensidade) : toColor(po.corA), f));
        rlEnd();
        rlDrawRenderBatchActive();  // o uniforme do próximo portal só vale depois deste desenho
    }
    EndShaderMode();
}

void ArcanoRenderer::drawGlow(const Camera3D& cam, Environment& env, float tempo) {
    if (!loaded_) return;
    const View v = makeView(cam);
    Shader glow = env.glowShader();
    const int locAdd = GetShaderLocation(glow, "additive");
    const int locBoost = GetShaderLocation(glow, "boost");
    const float um = 1.0f;
    const float boost = 1.8f;

    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    rlDisableBackfaceCulling();

    BeginShaderMode(glow);
    SetShaderValue(glow, locAdd, &um, SHADER_UNIFORM_FLOAT);
    SetShaderValue(glow, locBoost, &boost, SHADER_UNIFORM_FLOAT);
    drawRunePass(v, tempo);
    drawGlyphPass(v, tempo);
    drawBillboards(v, tempo);
    particles_.draw(cam, tex_.ponto, 60.0f);
    rlSetTexture(0);
    rlDrawRenderBatchActive();
    EndShaderMode();

    drawPortalVortex(v, env, tempo);

    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    EndBlendMode();
}

} // namespace warlock::fe
