#include "mount/BreathFx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "Convert.hpp"
#include "raymath.h"
#include "render/Environment.hpp"
#include "rlgl.h"

namespace warlock::fe {
namespace {

constexpr size_t kMaxParticulas = 1100;
constexpr int kCelula = 128;           // px de cada quadro do atlas 2x2
constexpr uint8_t kQuadroSuave = 3;    // ponto de luz redondo
constexpr float kChaoArde = 2.6f;      // s com chamas no chão
constexpr float kChaoMarca = 6.0f;     // s até o chamuscado sumir

float hash(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
}

float noise(float x, float y) {
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    float fx = x - std::floor(x), fy = y - std::floor(y);
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash(ix, iy) + (hash(ix + 1, iy) - hash(ix, iy)) * fx;
    const float b = hash(ix, iy + 1) + (hash(ix + 1, iy + 1) - hash(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}

float fbm(float x, float y) {
    float s = 0.0f, amp = 0.5f;
    for (int i = 0; i < 5; ++i) {
        s += amp * noise(x, y);
        x = x * 2.03f + 17.1f;
        y = y * 2.01f + 9.7f;
        amp *= 0.5f;
    }
    return s;
}

float smooth(float a, float b, float v) {
    const float t = std::clamp((v - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

unsigned char byte(float v) { return static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255.0f); }

// Cor pré-multiplicada da chama pela idade: rgb soma luz, alfa cobre o fundo.
// Jovem quase só soma (núcleo claro); velha cobre (fumaça escura).
struct Tom { float t, r, g, b, a; };
constexpr std::array<Tom, 6> kFogo{{{0.00f, 0.85f, 0.72f, 0.42f, 0.30f},
                                    {0.18f, 0.82f, 0.46f, 0.12f, 0.38f},
                                    {0.45f, 0.66f, 0.21f, 0.035f, 0.42f},
                                    {0.70f, 0.34f, 0.07f, 0.015f, 0.36f},
                                    {0.86f, 0.09f, 0.035f, 0.025f, 0.24f},
                                    {1.00f, 0.0f, 0.0f, 0.0f, 0.0f}}};

Color fire(float t) {
    size_t i = 1;
    while (i + 1 < kFogo.size() && kFogo[i].t < t) ++i;
    const Tom &a = kFogo[i - 1], &b = kFogo[i];
    const float k = std::clamp((t - a.t) / (b.t - a.t), 0.0f, 1.0f);
    const auto m = [k](float x, float y) { return x + (y - x) * k; };
    return Color{byte(m(a.r, b.r)), byte(m(a.g, b.g)), byte(m(a.b, b.b)), byte(m(a.a, b.a))};
}

Texture2D buildAtlas() {
    const int n = kCelula * 2;
    Image img = GenImageColor(n, n, BLANK);
    Color* px = static_cast<Color*>(img.data);
    for (int q = 0; q < 4; ++q) {
        const int ox = (q % 2) * kCelula, oy = (q / 2) * kCelula;
        for (int y = 0; y < kCelula; ++y) {
            for (int x = 0; x < kCelula; ++x) {
                const float u = (static_cast<float>(x) + 0.5f) / kCelula * 2.0f - 1.0f;
                const float v = (static_cast<float>(y) + 0.5f) / kCelula * 2.0f - 1.0f;
                const float r = std::sqrt(u * u + v * v);
                float c, a;
                if (q == kQuadroSuave) {
                    a = std::pow(std::max(0.0f, 1.0f - r), 2.2f);
                    c = a;
                } else {
                    // labaredas: ruído dobrado sobre si mesmo rasga a borda e escurece o miolo
                    const float s = static_cast<float>(q) * 31.7f;
                    const float wx = fbm(u * 1.7f + s, v * 1.7f), wy = fbm(u * 1.7f, v * 1.7f + s + 5.2f);
                    const float f = fbm(u * 2.4f + wx * 2.2f + s, v * 2.4f + wy * 2.2f + s);
                    a = smooth(0.12f, 0.78f, (1.0f - r) * 0.95f + (f - 0.48f) * 1.35f) * smooth(1.0f, 0.74f, r);
                    c = a * (0.45f + 1.05f * smooth(0.3f, 0.72f, f));
                }
                const unsigned char k = byte(c);
                px[(oy + y) * n + ox + x] = Color{k, k, k, byte(a)};
            }
        }
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
}

Vector3 mad(Vector3 a, Vector3 b, float k) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }

} // namespace

void BreathFx::load() { atlas_ = buildAtlas(); }

void BreathFx::unload() {
    if (atlas_.id > 0) UnloadTexture(atlas_);
    atlas_ = Texture2D{};
}

void BreathFx::reset() {
    ps_.clear();
    chao_.clear();
    emChamas_.clear();
    restoChamas_.clear();
    brilho_ = forcaJato_ = fumegando_ = 0.0f;
}

float BreathFx::rnd() {
    semente_ ^= semente_ << 13;
    semente_ ^= semente_ >> 17;
    semente_ ^= semente_ << 5;
    return static_cast<float>(semente_ & 0xFFFFFFu) / 16777216.0f;
}

void BreathFx::add(const Particula& p) {
    if (ps_.size() < kMaxParticulas) ps_.push_back(p);
}

// Labareda solta que sobe (chão em brasa, impacto, alvos em chamas).
void BreathFx::flame(Vector3 pos, float espalha, float tamanho, float sobe) {
    Particula p;
    const float a = rnd(0.0f, 2.0f * PI), r = espalha * std::sqrt(rnd());
    p.pos = {pos.x + std::cos(a) * r, pos.y + rnd(0.0f, 0.15f), pos.z + std::sin(a) * r};
    p.vel = {rnd(-0.4f, 0.4f), sobe * rnd(0.6f, 1.2f), rnd(-0.4f, 0.4f)};
    p.vida = rnd(0.5f, 0.95f);
    p.r0 = tamanho * rnd(0.8f, 1.2f);
    p.r1 = tamanho * 0.3f;
    p.alto = rnd(1.5f, 2.3f);
    p.giro = rnd(-22.0f, 22.0f);
    p.velGiro = rnd(-30.0f, 30.0f);
    p.quadro = static_cast<uint8_t>(rnd() * 2.99f);
    add(p);
}

void BreathFx::jet(const BreathState& s, const BreathDef& d, Vector3 boca, Vector3 dir, float dt) {
    const Vector3 lado = Vector3Normalize(Vector3CrossProduct(dir, std::fabs(dir.y) > 0.95f ? Vector3{1, 0, 0} : Vector3{0, 1, 0}));
    const Vector3 cima = Vector3CrossProduct(lado, dir);
    const float abre = std::tan(d.angulo * 0.5f * DEG2RAD);
    restoJato_ += dt * 300.0f;
    for (; restoJato_ >= 1.0f; restoJato_ -= 1.0f) {
        const float v = d.velocidade * rnd(0.82f, 1.12f);
        const float a = rnd(0.0f, 2.0f * PI), r = abre * 0.62f * std::sqrt(rnd());
        Vector3 rumo = mad(mad(dir, lado, std::cos(a) * r), cima, std::sin(a) * r);
        Particula p;
        const float adianta = rnd() * dt;  // espalha o nascimento dentro do quadro
        p.pos = mad(boca, rumo, v * adianta);
        p.vel = Vector3Scale(rumo, v);
        p.t = adianta;
        p.vida = d.alcance / d.velocidade * rnd(0.85f, 1.3f);
        p.r0 = rnd(0.13f, 0.22f);
        p.r1 = rnd(1.15f, 1.9f);
        p.giro = rnd(0.0f, 360.0f);
        p.velGiro = rnd(-220.0f, 220.0f);
        p.limite = s.espalha ? s.alcance : 1e9f;
        p.quadro = static_cast<uint8_t>(rnd() * 2.99f);
        add(p);
        if (rnd() < 0.16f) {  // brasas que escapam do jato
            Particula b = p;
            b.tipo = Kind::Brasa;
            b.vel = Vector3Add(Vector3Scale(b.vel, rnd(0.6f, 1.05f)), Vector3{rnd(-2.5f, 2.5f), rnd(-0.5f, 3.0f), rnd(-2.5f, 2.5f)});
            b.vida = rnd(0.7f, 1.5f);
            b.r0 = rnd(0.018f, 0.04f);
            b.quadro = kQuadroSuave;
            add(b);
        }
    }
}

void BreathFx::impact(const World& world, const BreathState& s, const BreathDef& d, Vector3 boca, Vector3 dir, float dt) {
    if (!s.espalha || s.alcance < 0.4f) return;
    const Vector3 fim = mad(boca, dir, std::max(0.0f, s.alcance - 0.15f));
    const float piso = world.supportHeight(fromRl(fim), 0.3f, fim.y + 0.4f);
    const bool noChao = fim.y - piso < 0.7f;
    restoImpacto_ += dt * 75.0f;
    for (; restoImpacto_ >= 1.0f; restoImpacto_ -= 1.0f) {
        flame(noChao ? Vector3{fim.x, piso, fim.z} : fim, d.raioImpacto * (noChao ? 0.9f : 0.4f), rnd(0.5f, 1.0f), rnd(1.5f, 3.6f));
    }
    if (!noChao) return;
    for (int i = 0; i < 2; ++i) {
        const float a = rnd(0.0f, 2.0f * PI), r = d.raioImpacto * 0.75f * rnd();
        const Vector3 c{fim.x + std::cos(a) * r, piso, fim.z + std::sin(a) * r};
        const bool perto = std::any_of(chao_.begin(), chao_.end(), [&](const Brasido& b) {
            return b.t < 1.0f && Vector3Distance(b.pos, c) < 0.85f;
        });
        if (!perto && chao_.size() < 48) chao_.push_back({c, 0.0f, rnd(0.8f, 1.3f), 0.0f});
    }
}

void BreathFx::update(float dt, const World& world, const Entity* e, const BreathDef* def, Vector3 boca, Vector3 dir) {
    dt = std::min(dt, 0.05f);
    const BreathState* s = e && def ? &e->montaria.sopro : nullptr;
    const BreathPhase fase = s ? s->fase : BreathPhase::Nenhuma;
    float alvoBrilho = 0.0f, alvoJato = 0.0f;
    if (fase != BreathPhase::Nenhuma) {
        boca_ = boca;
        dir_ = dir;
        cor_ = Color{def->cor[0], def->cor[1], def->cor[2], 255};
    }
    if (fase == BreathPhase::Preparo) {
        const float k = std::clamp(s->tempo / std::max(0.01f, def->preparo), 0.0f, 1.0f);
        alvoBrilho = k * k;
        restoSucao_ += dt * (30.0f + 130.0f * k);
        for (; restoSucao_ >= 1.0f; restoSucao_ -= 1.0f) {  // brasas sugadas para a garganta
            Particula p;
            p.tipo = Kind::Sucao;
            const Vector3 fora = Vector3Normalize(Vector3{rnd(-1, 1), rnd(-1, 1), rnd(-1, 1)});
            p.vida = rnd(0.2f, 0.34f);
            p.pos = Vector3Add(mad(boca, dir, 0.5f), Vector3Scale(fora, rnd(0.8f, 1.6f)));
            p.vel = Vector3Scale(Vector3Subtract(boca, p.pos), 1.0f / p.vida);
            p.r0 = rnd(0.02f, 0.045f);
            p.quadro = kQuadroSuave;
            add(p);
        }
    } else if (fase == BreathPhase::Jato) {
        alvoBrilho = alvoJato = 1.0f;
        fumegando_ = 1.3f;
        alcance_ = s->alcance;
        jet(*s, *def, boca, dir, dt);
        impact(world, *s, *def, boca, dir, dt);
    } else if (fumegando_ > 0.0f && s) {
        fumegando_ -= dt;
        boca_ = boca;
        restoFumaca_ += dt * 16.0f * std::max(0.0f, fumegando_);
        for (; restoFumaca_ >= 1.0f; restoFumaca_ -= 1.0f) {
            Particula p;
            p.tipo = Kind::Fumaca;
            p.pos = boca;
            p.vel = Vector3Add(Vector3Scale(dir, rnd(0.5f, 1.4f)), Vector3{0.0f, rnd(0.3f, 0.8f), 0.0f});
            p.vida = rnd(0.7f, 1.2f);
            p.r0 = 0.1f;
            p.r1 = rnd(0.4f, 0.7f);
            p.giro = rnd(0.0f, 360.0f);
            p.velGiro = rnd(-40.0f, 40.0f);
            p.quadro = static_cast<uint8_t>(rnd() * 2.99f);
            add(p);
        }
    }
    brilho_ += (alvoBrilho - brilho_) * std::min(1.0f, 9.0f * dt);
    forcaJato_ += (alvoJato - forcaJato_) * std::min(1.0f, 8.0f * dt);

    // Chão em brasa
    for (Brasido& b : chao_) {
        b.t += dt;
        if (b.t > kChaoArde) continue;
        b.resto += dt * 22.0f * (1.0f - b.t / kChaoArde);
        for (; b.resto >= 1.0f; b.resto -= 1.0f) flame(b.pos, b.raio * 0.7f, 0.5f * (1.15f - 0.6f * b.t / kChaoArde), 1.1f);
    }
    chao_.erase(std::remove_if(chao_.begin(), chao_.end(), [](const Brasido& b) { return b.t >= kChaoMarca; }), chao_.end());

    // Quem foi atingido segue em chamas enquanto a queimadura dura
    for (auto it = emChamas_.begin(); it != emChamas_.end();) {
        it->second -= dt;
        const Entity* a = world.get(it->first);
        if (it->second <= 0.0f || !a) {
            restoChamas_.erase(it->first);
            it = emChamas_.erase(it);
            continue;
        }
        float& resto = restoChamas_[it->first];
        resto += dt * 34.0f * std::min(1.0f, it->second);
        const float corpo = a->combate.vivo ? a->altura * 0.75f : 0.3f;
        for (; resto >= 1.0f; resto -= 1.0f) {
            flame(Vector3{a->pos.x, a->pos.y + a->elevacao + a->alturaVoo + rnd(0.1f, corpo), a->pos.z}, a->raio * 0.9f, 0.4f, 1.5f);
        }
        ++it;
    }

    for (Particula& p : ps_) {
        p.t += dt;
        const float passo = Vector3Length(p.vel) * dt;
        switch (p.tipo) {
        case Kind::Fogo:
            p.vel = Vector3Scale(p.vel, std::exp(-0.55f * dt));
            p.vel.y += (0.8f + 3.0f * p.t / p.vida) * dt;  // o ar quente sobe
            break;
        case Kind::Fumaca:
            p.vel = Vector3Scale(p.vel, std::exp(-1.2f * dt));
            p.vel.y += 0.6f * dt;
            break;
        case Kind::Brasa:
            p.vel = Vector3Scale(p.vel, std::exp(-1.4f * dt));
            p.vel.y -= 4.0f * dt;
            p.vel.x += std::sin(p.giro + p.t * 13.0f) * 6.0f * dt;
            break;
        case Kind::Sucao:
            break;
        }
        p.pos = mad(p.pos, p.vel, dt);
        p.giro += p.velGiro * dt;
        p.limite -= passo;
        if (p.tipo == Kind::Fogo && p.limite <= 0.0f && p.limite > -1e8f) {  // bateu: abre em leque
            const float v = Vector3Length(p.vel) * 0.32f;
            const float a = rnd(0.0f, 2.0f * PI);
            p.vel = {std::cos(a) * v, std::fabs(p.vel.y) * 0.1f + rnd(0.5f, 2.2f), std::sin(a) * v};
            p.vida = std::min(p.vida, p.t + 0.45f);
            p.limite = 1e9f;
        }
        const float piso = p.tipo == Kind::Sucao ? -1e9f : world.groundHeight(fromRl(p.pos)) + 0.06f;
        if (p.pos.y < piso) {
            p.pos.y = piso;
            p.vel.y = p.tipo == Kind::Brasa ? std::fabs(p.vel.y) * 0.3f : rnd(0.2f, 0.9f);
            p.vel.x *= 0.7f;
            p.vel.z *= 0.7f;
        }
    }
    ps_.erase(std::remove_if(ps_.begin(), ps_.end(), [](const Particula& p) { return p.t >= p.vida; }), ps_.end());
}

void BreathFx::pushLights(Environment& env, float tempo) const {
    const float treme = 0.86f + 0.09f * std::sin(tempo * 31.0f) + 0.07f * std::sin(tempo * 47.0f + 1.3f);
    if (brilho_ > 0.02f) env.pushDynamicLight(mad(boca_, dir_, 0.6f), cor_, 7.0f, 0.9f * brilho_ * treme);
    if (forcaJato_ > 0.02f && alcance_ > 1.0f) {
        env.pushDynamicLight(mad(boca_, dir_, alcance_ * 0.45f), cor_, 11.0f, 1.2f * forcaJato_ * treme);
        Vector3 fim = mad(boca_, dir_, alcance_ * 0.88f);
        fim.y += 0.6f;
        env.pushDynamicLight(fim, cor_, 13.0f, 1.5f * forcaJato_ * (1.72f - treme));
    }
    float forca = 0.0f;  // um só ponto de luz para o chão que ainda arde
    Vector3 centro{};
    for (const Brasido& b : chao_) {
        const float k = std::max(0.0f, 1.0f - b.t / kChaoArde);
        centro = mad(centro, b.pos, k);
        forca += k;
    }
    if (forca > 0.05f) {
        centro = Vector3Scale(centro, 1.0f / forca);
        centro.y += 0.8f;
        env.pushDynamicLight(centro, cor_, 8.0f, std::min(1.4f, 0.35f * forca) * treme);
    }
}

void BreathFx::draw(const Camera3D& cam) const {
    if (atlas_.id == 0 || (ps_.empty() && chao_.empty() && brilho_ < 0.02f)) return;
    const Vector3 olho = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 dirX = Vector3Normalize(Vector3CrossProduct(olho, cam.up));
    const Vector3 dirY = Vector3CrossProduct(dirX, olho);

    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    BeginBlendMode(BLEND_ALPHA_PREMULTIPLY);
    rlSetTexture(atlas_.id);

    const auto quad = [](Vector3 c, Vector3 ex, Vector3 ey, uint8_t quadro, Color cor) {
        const float u0 = (quadro % 2) * 0.5f + 0.004f, v0 = (quadro / 2) * 0.5f + 0.004f;
        const float u1 = u0 + 0.492f, v1 = v0 + 0.492f;
        rlColor4ub(cor.r, cor.g, cor.b, cor.a);
        rlTexCoord2f(u0, v1); rlVertex3f(c.x - ex.x - ey.x, c.y - ex.y - ey.y, c.z - ex.z - ey.z);
        rlTexCoord2f(u1, v1); rlVertex3f(c.x + ex.x - ey.x, c.y + ex.y - ey.y, c.z + ex.z - ey.z);
        rlTexCoord2f(u1, v0); rlVertex3f(c.x + ex.x + ey.x, c.y + ex.y + ey.y, c.z + ex.z + ey.z);
        rlTexCoord2f(u0, v0); rlVertex3f(c.x - ex.x + ey.x, c.y - ex.y + ey.y, c.z - ex.z + ey.z);
    };

    rlBegin(RL_QUADS);
    // Chamuscado: escuro que cobre, com brasa enquanto arde
    for (const Brasido& b : chao_) {
        const float nasce = std::min(1.0f, b.t * 4.0f);
        const float some = std::clamp((kChaoMarca - b.t) / 2.0f, 0.0f, 1.0f);
        const float brasa = std::max(0.0f, 1.0f - b.t / kChaoArde) * nasce;
        const Vector3 c{b.pos.x, b.pos.y + 0.03f, b.pos.z};
        const float r = b.raio * 1.5f;
        quad(c, {r, 0, 0}, {0, 0, r}, static_cast<uint8_t>(static_cast<int>(b.raio * 97.0f) % 3),
             Color{byte(0.55f * brasa), byte(0.13f * brasa), byte(0.02f * brasa), byte(0.75f * nasce * some)});
    }

    // De trás para a frente: as chamas velhas cobrem o que está atrás delas
    std::vector<std::pair<float, const Particula*>> ordem;
    ordem.reserve(ps_.size());
    for (const Particula& p : ps_) {
        const float d = Vector3DotProduct(Vector3Subtract(p.pos, cam.position), olho);
        if (d > 0.1f) ordem.push_back({d, &p});
    }
    std::sort(ordem.begin(), ordem.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [dist, pp] : ordem) {
        const Particula& p = *pp;
        const float k = std::clamp(p.t / p.vida, 0.0f, 1.0f);
        if (p.tipo == Kind::Brasa || p.tipo == Kind::Sucao) {  // risco de luz ao longo do movimento
            const float a = p.tipo == Kind::Sucao ? std::min(1.0f, k * 4.0f) : 1.0f - k * k;
            Vector3 ex = Vector3Subtract(p.vel, Vector3Scale(olho, Vector3DotProduct(p.vel, olho)));
            const float vel = Vector3Length(ex);
            ex = vel > 0.01f ? Vector3Scale(ex, 1.0f / vel) : dirX;
            const Vector3 ey = Vector3CrossProduct(ex, olho);
            const float r = p.r0 * 1.8f;
            quad(p.pos, Vector3Scale(ex, r + std::min(0.35f, vel * 0.02f)), Vector3Scale(ey, r), kQuadroSuave,
                 Color{byte(a), byte(0.55f * a), byte(0.16f * a), 0});
            continue;
        }
        const float r = p.r0 + (p.r1 - p.r0) * (1.0f - (1.0f - k) * (1.0f - k));
        Color cor;
        if (p.tipo == Kind::Fumaca) {
            const float a = 0.34f * std::min(1.0f, k * 5.0f) * (1.0f - k);
            cor = Color{byte(0.14f * a), byte(0.12f * a), byte(0.12f * a), byte(a)};
        } else {
            cor = fire(p.alto > 1.0f ? 0.2f + 0.8f * k : k);
            if (p.alto > 1.0f) {  // labareda em pé: acende e apaga aos poucos
                const float f = std::min(1.0f, k * 5.0f) * 0.8f;
                cor = Color{byte(cor.r / 255.0f * f), byte(cor.g / 255.0f * f), byte(cor.b / 255.0f * f), byte(cor.a / 255.0f * f)};
            }
            if (dist < 3.0f) {  // colada na câmera, some para não tapar a tela
                const float f = std::clamp((dist - 0.8f) / 2.2f, 0.0f, 1.0f);
                cor = Color{byte(cor.r / 255.0f * f), byte(cor.g / 255.0f * f), byte(cor.b / 255.0f * f), byte(cor.a / 255.0f * f)};
            }
        }
        const float c = std::cos(p.giro * DEG2RAD) * r, s = std::sin(p.giro * DEG2RAD) * r;
        const float h = p.alto;
        quad(h > 1.0f ? Vector3{p.pos.x, p.pos.y + r * h * 0.55f, p.pos.z} : p.pos,
             Vector3Add(Vector3Scale(dirX, c), Vector3Scale(dirY, s)),
             Vector3Add(Vector3Scale(dirX, -s * h), Vector3Scale(dirY, c * h)), p.quadro, cor);
    }
    if (brilho_ > 0.02f) {  // clarão na garganta
        const float r = 0.5f + 0.55f * brilho_ + 0.35f * forcaJato_;
        const float f = 0.75f * brilho_;
        const Color cor{byte(f), byte(0.55f * f), byte(0.2f * f), 0};
        quad(boca_, Vector3Scale(dirX, r), Vector3Scale(dirY, r), kQuadroSuave, cor);
        quad(boca_, Vector3Scale(dirX, r * 0.5f), Vector3Scale(dirY, r * 0.5f), kQuadroSuave, cor);
    }
    rlEnd();
    rlSetTexture(0);
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

} // namespace warlock::fe
