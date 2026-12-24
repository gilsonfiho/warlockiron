// [#124] Tiro com arco: o corpo vira de lado para o alvo, o braço do arco estende, a outra
// mão encaixa a flecha, puxa a corda até o queixo e solta. A pose é feita por cinemática
// inversa sobre a locomoção, então serve para qualquer raça com braços e para atirar andando.
#include "character/CharacterRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "character/PoseEditor.hpp"
#include "combat/ProjectileFx.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

constexpr float kGiroBacia = 26.0f * DEG2RAD;    // quadril e pernas de lado
constexpr float kGiroTronco = 42.0f * DEG2RAD;   // o resto, espalhado pela coluna
constexpr float kOmoplata = 14.0f * DEG2RAD;     // recuo do ombro da corda
constexpr float kDedosCorda = 48.0f * DEG2RAD;   // dedos em gancho na corda
constexpr float kDedosArco = 62.0f * DEG2RAD;    // punho fechado no arco
constexpr float kErgue = 0.10f;                  // s para erguer o arco
constexpr float kSegue = 0.22f;                  // s com o arco erguido depois de soltar
constexpr float kBaixa = 0.28f;                  // s para baixar o arco
constexpr float kFlecha = 0.72f;                 // m, comprimento da flecha encaixada

float smooth(float a, float b, float x) {
    const float t = Clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

void CharacterRenderer::updateBow(const Entity& e, AnimState& s, float dt) const {
    s.desdeSolta += dt;
    if (e.combate.disparos != s.disparosVistos) {
        s.disparosVistos = e.combate.disparos;
        s.desdeSolta = 0.0f;
    }
    BowAim& b = s.arco;
    if (e.empunhada.arco.empty() || s.armaModelo < 0 || !e.combate.vivo) {
        b = BowAim{};
        return;
    }
    const float total = e.combate.preparoTiro;
    float u = total > 0.0f && e.combate.faltaSoltar > 0.0f ? 1.0f - e.combate.faltaSoltar / total : -1.0f;
    // WARLOCK_DEBUG_FASE=0..1 congela o preparo do jogador nesse ponto (prints).
    static const char* fase = std::getenv("WARLOCK_DEBUG_FASE");
    if (fase && e.kind == EntityKind::Player) u = Clamp(static_cast<float>(std::atof(fase)), 0.0f, 1.0f);
    if (u >= 0.0f) {
        b.peso = fase ? 1.0f : std::min(1.0f, b.peso + dt / kErgue);
        b.puxada = smooth(0.25f, 0.85f, u);  // o fim do preparo é a mira, com a corda toda puxada
        b.flecha = u > 0.12f;
        return;
    }
    b.flecha = false;
    if (s.desdeSolta < kSegue) {
        b.puxada = 1.0f + 0.12f * smooth(0.0f, 0.08f, s.desdeSolta);  // a mão escapa para trás
    } else {
        b.peso = std::max(0.0f, b.peso - dt / kBaixa);
    }
}

void CharacterRenderer::applyBow(const ModelAsset& a, const BowAim& arco, int mao) const {
    const LegRig& l = a.perna;
    const Model& m = a.model;
    const HandRig& hArco = a.maos[mao];
    const HandRig& hCorda = a.maos[1 - mao];
    if (!hArco.ok() || !hCorda.ok() || !hArco.bracoOk() || !hCorda.bracoOk() || l.bacia < 0 ||
        poseA_.size() < static_cast<size_t>(m.boneCount)) {
        return;
    }
    const std::vector<Transform> antes = poseA_;
    PoseEditor ed(m, poseA_);
    const Vector3 cima{0.0f, 1.0f, 0.0f};
    const Vector3 baixo{0.0f, -1.0f, 0.0f};
    const Vector3 frente = l.frente;
    const Vector3 foraArco = mao == 1 ? Vector3Negate(l.lado) : l.lado;  // lado do braço do arco
    const Vector3 foraCorda = Vector3Negate(foraArco);

    // Corpo de lado: o ombro do arco vai para a frente; a cabeça continua no alvo.
    const Vector3 eixo = Vector3CrossProduct(foraArco, frente);
    std::vector<int> coluna;
    for (int b = ed.parent(hArco.clavicula); b >= 0 && b != l.bacia; b = ed.parent(b)) coluna.push_back(b);
    ed.rotate(l.bacia, eixo, kGiroBacia);
    for (int b : coluna) ed.rotate(b, eixo, kGiroTronco / static_cast<float>(coluna.size()));
    ed.rotate(l.pescoco, eixo, -(kGiroBacia + kGiroTronco) * 0.9f);

    // Linha da flecha: passa logo ao lado do queixo, para a frente.
    int cabeca = l.pescoco;
    for (int b = 0; b < m.boneCount; ++b) {
        if (l.pescoco >= 0 && m.bones[b].parent == l.pescoco) {
            cabeca = b;
            break;
        }
    }
    if (cabeca < 0) return;
    auto comprimento = [&](const HandRig& h) {
        const int ante = ed.parent(h.mao);
        return Vector3Distance(ed.pos(h.braco), ed.pos(ante)) + Vector3Distance(ed.pos(ante), ed.pos(h.mao));
    };
    const float braco = comprimento(hArco);
    const float palmo = Vector3Distance(ed.pos(hArco.mao), ed.pos(hArco.medio));
    const Vector3 ombro = ed.pos(hArco.braco);
    Vector3 linha = Vector3Add(ed.pos(cabeca), Vector3Scale(foraCorda, 0.5f * palmo));
    linha.y = 0.55f * linha.y + 0.45f * ombro.y;  // entre o queixo e o ombro

    // Punho do arco: o ponto dessa linha que o braço quase esticado alcança.
    const Vector3 doOmbro = Vector3Subtract(linha, ombro);
    const Vector3 desvio = Vector3Subtract(doOmbro, Vector3Scale(frente, Vector3DotProduct(doOmbro, frente)));
    const float alcance = braco * 0.97f;
    const float avanco = std::sqrt(std::max(0.05f * alcance * alcance, alcance * alcance - Vector3DotProduct(desvio, desvio)));
    const Vector3 punhoArco = Vector3Add(Vector3Add(ombro, desvio), Vector3Scale(frente, avanco));

    auto segura = [&](const HandRig& h, Vector3 punho, Vector3 polo, Vector3 dentro, float dobra) {
        const int ante = ed.parent(h.mao);
        ed.reach(h.braco, ante, h.mao, punho, polo);
        ed.align(h.mao, Vector3Subtract(ed.pos(h.medio), ed.pos(h.mao)), frente);
        Vector3 nos = Vector3Subtract(ed.pos(h.indicador), ed.pos(h.minimo));  // indicador para cima
        nos = Vector3Subtract(nos, Vector3Scale(frente, Vector3DotProduct(nos, frente)));
        ed.rotate(h.mao, frente, std::atan2(Vector3DotProduct(Vector3CrossProduct(nos, cima), frente), Vector3DotProduct(nos, cima)));
        const Vector3 eixoDobra = Vector3CrossProduct(frente, dentro);
        for (int b = 0; b < m.boneCount; ++b) {
            if (b == h.mao || !ed.under(b, h.mao)) continue;
            if (std::string(m.bones[b].name).rfind("thumb", 0) == 0) continue;
            ed.rotate(b, eixoDobra, dobra);
        }
    };
    segura(hArco, punhoArco, Vector3Add(foraArco, Vector3Scale(baixo, 1.2f)), foraCorda, kDedosArco);

    // Mão da corda: do repouso (um palmo e meio atrás do arco) até o queixo.
    const Vector3 boca = Vector3Add(ed.pos(cabeca), Vector3Scale(frente, 1.1f * palmo));
    const float total = Vector3DotProduct(Vector3Subtract(punhoArco, boca), frente) + 0.8f * palmo;
    const float solta = 1.7f * palmo;
    const float puxada = solta + (std::max(total, solta) - solta) * arco.puxada;
    const Vector3 punhoCorda = Vector3Subtract(punhoArco, Vector3Scale(frente, puxada + 0.1f * palmo));
    // A omoplata recua junto, senão o ombro torce e abre a manga da roupa.
    ed.rotate(hCorda.clavicula, eixo, kOmoplata * std::min(arco.puxada, 1.0f));
    segura(hCorda, punhoCorda, Vector3Add(Vector3Add(foraCorda, Vector3Scale(cima, 0.1f)), Vector3Scale(frente, -0.45f)),
           foraArco, kDedosCorda);

    if (arco.peso < 1.0f) {
        const float w = smooth(0.0f, 1.0f, arco.peso);
        for (size_t b = 0; b < antes.size(); ++b) {
            Transform& t = poseA_[b];
            t.translation = Vector3Lerp(antes[b].translation, t.translation, w);
            t.rotation = QuaternionSlerp(antes[b].rotation, t.rotation, w);
        }
    }
}

void CharacterRenderer::drawBowString(const ModelAsset& a, const Entity& e, const AnimState& s, const Matrix& corpo,
                                      Vector3 centro, Vector3 X, Vector3 Y, Vector3 Z, float k) const {
    const BowShape& f = e.empunhada.arco;
    const Color cor{e.empunhada.cor[0], e.empunhada.cor[1], e.empunhada.cor[2], 255};
    auto ponto = [&](float x, float y, float z) {
        return Vector3Add(centro, Vector3Add(Vector3Scale(X, x * k), Vector3Add(Vector3Scale(Y, y * k), Vector3Scale(Z, z * k))));
    };
    const HandRig& h = a.maos[1 - s.armaMao];
    float recuo = f.pontaZ;  // onde a corda dobra, no eixo da flecha
    const bool puxando = s.arco.flecha && h.ok();
    if (puxando) {
        // A corda acompanha os nós dos dedos da outra mão.
        const Vector3 nos = Vector3Transform(poseA_[static_cast<size_t>(h.medio)].translation, corpo);
        recuo = std::min(recuo, Vector3DotProduct(Vector3Subtract(nos, centro), Z) / k);
    } else if (s.desdeSolta < 0.25f) {  // vibra depois de soltar
        recuo += 0.035f * std::exp(-14.0f * s.desdeSolta) * std::sin(s.desdeSolta * 130.0f);
    }
    const Vector3 meio = ponto(0.0f, 0.0f, recuo);
    const Color fio = ColorLerp(cor, WHITE, 0.35f);
    DrawCylinderEx(ponto(0.0f, f.pontaY, f.pontaZ), meio, 0.0035f * k, 0.0035f * k, 5, fio);
    DrawCylinderEx(meio, ponto(0.0f, -f.pontaY, f.pontaZ), 0.0035f * k, 0.0035f * k, 5, fio);
    if (puxando) drawArrow(meio, Z, std::max(kFlecha * k, (f.pega - recuo) * k + 0.08f), cor, 0.35f + 0.65f * s.arco.puxada);
}

} // namespace warlock::fe
