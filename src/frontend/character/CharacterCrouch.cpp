// [#168] Agachar por cima de um clipe de pé: o corpo desce e as pernas dobram com
// os pés no mesmo lugar. Vale para quem não tem clipe de agachar (androide, robô
// quadrúpede) e para golpes e reações de quem está agachado.
#include "character/CharacterRenderer.hpp"

#include <algorithm>
#include <vector>

#include "character/PoseEditor.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

constexpr float kDesce = 0.34f;                  // fração da altura do quadril (bípedes)
constexpr float kDesceQuadrupede = 0.38f;        // fração da altura do ombro ao chão
constexpr float kInclina = 24.0f * DEG2RAD;      // tronco para a frente

int osso(const Model& m, const char* nome) {
    for (int b = 0; b < m.boneCount; ++b) {
        if (TextIsEqual(TextToLower(m.bones[b].name), nome)) return b;
    }
    return -1;
}

struct Perna {
    int coxa, canela, pe;
};

} // namespace

void CharacterRenderer::applyCrouch(const ModelAsset& a, float peso) const {
    const Model& m = a.model;
    const LegRig& l = a.perna;
    if (poseA_.size() < static_cast<size_t>(m.boneCount) || !m.bindPose) return;

    std::vector<Perna> pernas;
    int corpo = -1;
    const bool bipede = l.ok() && l.esquerdaOk() && l.bacia >= 0;
    if (bipede) {
        // No androide as coxas saem do osso "Body", não da bacia: desce o pai comum.
        corpo = m.bones[l.coxa].parent;
        pernas = {{l.coxa, l.canela, l.pe}, {l.coxaE, l.canelaE, l.peE}};
    } else {
        corpo = osso(m, "body");
        for (const char* canto : {"front", "back"}) {
            for (const char* lado : {"l", "r"}) {
                const Perna p{osso(m, TextFormat("%s_leg1.%s", canto, lado)), osso(m, TextFormat("%s_leg2.%s", canto, lado)),
                              osso(m, TextFormat("%s_leg3.%s", canto, lado))};
                if (p.coxa >= 0 && p.canela >= 0 && p.pe >= 0) pernas.push_back(p);
            }
        }
    }
    if (corpo < 0 || pernas.empty()) return;

    PoseEditor ed(m, poseA_);
    std::vector<Vector3> pes;
    std::vector<Vector3> joelhos;  // para que lado cada junta dobra
    std::vector<Quaternion> solas;
    float quadril = 0.0f;
    for (const Perna& p : pernas) {
        pes.push_back(ed.pos(p.pe));
        solas.push_back(poseA_[static_cast<size_t>(p.pe)].rotation);
        const Vector3 meio = Vector3Scale(Vector3Add(ed.pos(p.coxa), ed.pos(p.pe)), 0.5f);
        joelhos.push_back(bipede ? l.frente : Vector3Subtract(ed.pos(p.canela), meio));
        // No quadrúpede o último osso começa no joelho, longe do chão (y = 0).
        const float base = bipede ? m.bindPose[p.pe].translation.y : 0.0f;
        quadril += (m.bindPose[p.coxa].translation.y - base) / static_cast<float>(pernas.size());
    }
    const float desce = quadril * (bipede ? kDesce : kDesceQuadrupede) * peso;
    for (int b = 0; b < m.boneCount; ++b) {
        if (ed.under(b, corpo)) poseA_[static_cast<size_t>(b)].translation.y -= desce;
    }
    for (size_t i = 0; i < pernas.size(); ++i) {
        const Perna& p = pernas[i];
        ed.reach(p.coxa, p.canela, p.pe, pes[i], joelhos[i]);
        // O pé continua apoiado como estava.
        const Quaternion volta = QuaternionMultiply(solas[i], QuaternionInvert(poseA_[static_cast<size_t>(p.pe)].rotation));
        Vector3 eixo;
        float ang = 0.0f;
        QuaternionToAxisAngle(QuaternionNormalize(volta), &eixo, &ang);
        ed.rotate(p.pe, eixo, ang);
    }
    if (bipede && l.tronco >= 0) ed.rotate(l.tronco, Vector3CrossProduct(Vector3{0.0f, 1.0f, 0.0f}, l.frente), kInclina * peso);
}

} // namespace warlock::fe
