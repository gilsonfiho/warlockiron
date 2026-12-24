#include "combat/ProjectileFx.hpp"

#include <algorithm>
#include <cmath>

#include "Convert.hpp"
#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

constexpr float kFlecha = 0.85f;      // m; um pouco maior que a real, para ler de longe
constexpr float kVirote = 0.5f;
constexpr float kRastro = 9.0f;       // m de rastro atrás da flecha
constexpr float kRastroFica = 0.35f;  // s que o caminho da flecha continua aceso depois do impacto
constexpr float kImpacto = 0.32f;     // s do clarão
constexpr float kSome = 0.4f;         // s finais em que a flecha cravada apaga
constexpr float kCravada = 1.4f;      // s cravada (igual ao CombatShots)

Color alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

// A cor da arma, viva: tons claros somados ao cenário virariam um borrão branco.
Color vivid(Color c) {
    const Vector3 hsv = ColorToHSV(c);
    return ColorFromHSV(hsv.x, hsv.y < 0.08f ? hsv.y : std::max(hsv.y, 0.72f), 1.0f);
}

// Faixa voltada para a câmera, que afina e apaga até a cauda.
void ribbon(const Camera3D& cam, Vector3 cabeca, Vector3 cauda, float largura, Color cor, float a) {
    const Vector3 dir = Vector3Subtract(cabeca, cauda);
    Vector3 lado = Vector3CrossProduct(dir, Vector3Subtract(cam.position, cabeca));
    if (Vector3Length(lado) < 1e-5f) return;
    lado = Vector3Scale(Vector3Normalize(lado), largura);
    const Vector3 p0 = Vector3Add(cabeca, lado), p1 = Vector3Subtract(cabeca, lado);
    const unsigned char al = alpha(cor, a).a;
    rlBegin(RL_TRIANGLES);
    // Metade a metade, com o centro cheio e as bordas transparentes.
    for (const Vector3& borda : {p0, p1}) {
        rlColor4ub(cor.r, cor.g, cor.b, al);
        rlVertex3f(cabeca.x, cabeca.y, cabeca.z);
        rlColor4ub(cor.r, cor.g, cor.b, 0);
        rlVertex3f(borda.x, borda.y, borda.z);
        rlVertex3f(cauda.x, cauda.y, cauda.z);
    }
    rlEnd();
}

} // namespace

void drawArrow(Vector3 cauda, Vector3 direcao, float comprimento, Color cor, float brilho) {
    cor = vivid(cor);
    const Vector3 d = Vector3Normalize(direcao);
    const float g = comprimento / 0.8f;  // proporções medidas numa flecha de 0,8 m
    auto em = [&](float t) { return Vector3Add(cauda, Vector3Scale(d, t)); };
    const float ponta = comprimento - 0.11f * g;
    const Color claro = ColorLerp(cor, WHITE, 0.45f);
    DrawCylinderEx(cauda, em(ponta), 0.008f * g, 0.008f * g, 6, claro);
    DrawCylinderEx(em(ponta), em(comprimento), 0.026f * g, 0.0f, 6, claro);
    // Três penas
    Vector3 lado = Vector3CrossProduct(d, Vector3{0, 1, 0});
    if (Vector3Length(lado) < 1e-3f) lado = Vector3{1, 0, 0};
    lado = Vector3Normalize(lado);
    rlDisableBackfaceCulling();
    for (int i = 0; i < 3; ++i) {
        const Vector3 fora = Vector3Scale(Vector3RotateByAxisAngle(lado, d, PI * 0.5f + 2.0f * PI * static_cast<float>(i) / 3.0f), 0.042f * g);
        const Vector3 a = em(0.02f * g), b = em(0.17f * g);
        DrawTriangle3D(a, Vector3Add(em(-0.01f * g), fora), b, cor);
        DrawTriangle3D(Vector3Add(em(-0.01f * g), fora), Vector3Add(em(0.10f * g), fora), b, cor);
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    if (brilho <= 0.0f) return;
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    DrawCylinderEx(em(0.1f * g), em(comprimento), 0.024f * g, 0.034f * g, 8, alpha(cor, 0.35f * brilho));
    DrawSphereEx(em(ponta + 0.03f * g), 0.055f * g, 8, 8, alpha(cor, 0.45f * brilho));
    EndBlendMode();
    rlEnableDepthMask();
}

void ProjectileFx::update(float dt, const std::vector<Projectile>& projeteis, const World& world) {
    (void)dt;
    for (auto& [id, v] : vistos_) v.vivo = false;
    for (const Projectile& p : projeteis) {
        auto [it, novo] = vistos_.try_emplace(p.id);
        Visual& v = it->second;
        v.vivo = true;
        if (novo) {
            if (const Entity* a = world.get(p.atirador)) v.cor = vivid(Color{a->empunhada.cor[0], a->empunhada.cor[1], a->empunhada.cor[2], 255});
            v.forte = p.golpe == "tiro_carregado";
        }
        if (!p.cravado || !v.cravou) {
            v.pos = toRl(p.pos);
            if (Vector3Length(toRl(p.vel)) > 0.01f) v.direcao = Vector3Normalize(toRl(p.vel));
        }
        if (!p.cravado) continue;
        const Entity* alvo = world.get(p.alvo);
        if (!v.cravou) {
            v.cravou = true;
            v.noAlvo = alvo != nullptr;
            if (alvo) v.desvio = Vector3Subtract(v.pos, toRl(alvo->pos));
        }
        if (!v.noAlvo) continue;
        if (alvo && alvo->combate.vivo) v.pos = Vector3Add(toRl(alvo->pos), v.desvio);
        else v.some = true;
    }
    for (auto it = vistos_.begin(); it != vistos_.end();) it = it->second.vivo ? std::next(it) : vistos_.erase(it);
}

void ProjectileFx::draw(const Camera3D& cam, const std::vector<Projectile>& projeteis) const {
    rlDrawRenderBatchActive();
    for (const Projectile& p : projeteis) {
        const auto it = vistos_.find(p.id);
        if (it == vistos_.end()) continue;
        const Visual& v = it->second;
        const float escala = v.forte ? 1.25f : 1.0f;
        const float comp = (p.tipo == "virote" ? kVirote : kFlecha) * escala;
        if (!v.cravou) {
            const Vector3 ponta = toRl(p.pos);
            const Vector3 cauda = Vector3Subtract(ponta, Vector3Scale(v.direcao, comp));
            // O rastro nasce no arco: nunca passa de onde a flecha saiu.
            const float len = std::min(kRastro * escala, std::max(0.0f, p.percorrido - 0.5f));
            if (len > 0.05f) {
                const Vector3 fim = Vector3Subtract(ponta, Vector3Scale(v.direcao, len));
                BeginBlendMode(BLEND_ADDITIVE);
                rlDisableDepthMask();
                rlDisableBackfaceCulling();
                ribbon(cam, ponta, fim, 0.20f * escala, v.cor, 0.55f);
                ribbon(cam, ponta, fim, 0.06f * escala, ColorLerp(v.cor, WHITE, 0.6f), 0.95f);
                rlDrawRenderBatchActive();
                rlEnableBackfaceCulling();
                // Vista por trás a flecha vira um ponto: o brilho cresce com a distância para não sumir.
                const float raio = std::max(0.13f, 0.011f * Vector3Distance(cam.position, ponta));
                DrawSphereEx(ponta, raio * escala, 10, 10, alpha(v.cor, 0.5f));
                EndBlendMode();
                rlEnableDepthMask();
            }
            // Perto do arqueiro só aparece o que já saiu do arco.
            if (p.percorrido > comp * 0.5f) drawArrow(cauda, v.direcao, comp, v.cor, 1.0f);
            continue;
        }
        const float apaga = std::clamp((kCravada - p.tempo) / kSome, 0.0f, 1.0f);
        if (!v.some && apaga > 0.0f) {  // enterrada um palmo
            const Vector3 cauda = Vector3Subtract(v.pos, Vector3Scale(v.direcao, comp * 0.75f));
            drawArrow(cauda, v.direcao, comp * (0.4f + 0.6f * apaga), v.cor, 0.6f * apaga);
        }
        // O voo dura poucos décimos de segundo: o caminho fica aceso um instante, para o olho acompanhar.
        if (p.tempo < kRastroFica) {
            const float resta = 1.0f - p.tempo / kRastroFica;
            const Vec3 d = p.origem - p.pos;
            const float longe = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
            const Vector3 fim = Vector3Add(v.pos, Vector3Scale(toRl(d), std::min(1.0f, kRastro * 1.6f * escala / std::max(0.01f, longe))));
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
            rlDisableBackfaceCulling();
            ribbon(cam, v.pos, fim, 0.14f * escala * resta, v.cor, 0.5f * resta);
            ribbon(cam, v.pos, fim, 0.04f * escala * resta, ColorLerp(v.cor, WHITE, 0.6f), 0.9f * resta);
            rlDrawRenderBatchActive();
            rlEnableBackfaceCulling();
            EndBlendMode();
            rlEnableDepthMask();
        }
        if (p.tempo < kImpacto) {
            const float u = p.tempo / kImpacto;
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
            DrawSphereEx(v.pos, (0.10f + 0.28f * u) * escala, 10, 10, alpha(v.cor, 0.55f * (1.0f - u)));
            for (int i = 0; i < 9; ++i) {  // faíscas para trás e para os lados
                const float ang = 2.399f * static_cast<float>(i);
                Vector3 d{std::cos(ang), 0.55f * std::sin(ang * 1.7f) + 0.35f, std::sin(ang)};
                d = Vector3Normalize(Vector3Subtract(d, Vector3Scale(v.direcao, 0.7f)));
                const Vector3 a = Vector3Add(v.pos, Vector3Scale(d, 0.65f * u * escala));
                DrawCylinderEx(a, Vector3Add(a, Vector3Scale(d, 0.16f * (1.0f - u))), 0.012f, 0.002f, 5, alpha(ColorLerp(v.cor, WHITE, 0.4f), 1.0f - u));
            }
            EndBlendMode();
            rlEnableDepthMask();
        }
    }
}

} // namespace warlock::fe
