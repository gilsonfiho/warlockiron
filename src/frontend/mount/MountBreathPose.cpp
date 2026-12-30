// [sopro] Pose do sopro de fogo (issue #178), somada por cima da animação da montaria: o pescoço
// recua e se arma, a cabeça mira, a mandíbula abre e, no chão, as asas se erguem. Sem sopro, o
// movimento original não muda.
#include <algorithm>
#include <cmath>

#include "mount/MountRenderer.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

float approach(float v, float alvo, float taxa, float dt) { return v + (alvo - v) * (1.0f - std::exp(-taxa * dt)); }

} // namespace

void MountRenderer::findBreathBones(Visual& v) const {
    if (!v.def->sopro.ativo()) return;
    const Asset& a = assets_[static_cast<size_t>(v.asset)];
    const auto acha = [&](const std::string& nome) {
        for (int b = 0; b < a.model.boneCount; ++b) {
            if (nome == a.model.bones[b].name) return b;
        }
        TraceLog(LOG_WARNING, "MONTARIA: %s sem o osso '%s' (sopro)", v.def->id.c_str(), nome.c_str());
        return -1;
    };
    for (int i = 0; i < 3; ++i) v.pescoco[static_cast<size_t>(i)] = acha("Pescoco" + std::to_string(i + 1));
    v.cabeca = acha("Cabeca");
    v.mandibula = acha("Mandibula");
    for (int b = 0; b < a.model.boneCount; ++b) {
        if (std::string(a.model.bones[b].name).rfind("Asa", 0) == 0) v.asas.push_back(b);
    }
    // Boca: a ponta da mandíbula na pose de repouso, um pouco para dentro e para cima.
    float maior = -1e9f;
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        const Mesh& m = a.model.meshes[mi];
        if (!m.boneIds || !m.boneWeights) continue;
        for (int i = 0; i < m.vertexCount; ++i) {
            if (static_cast<int>(m.boneIds[i * 4]) != v.mandibula || m.vertices[i * 3 + 2] <= maior) continue;
            maior = m.vertices[i * 3 + 2];
            v.boca = Vector3{0.0f, m.vertices[i * 3 + 1] + 0.07f, maior - 0.12f};
        }
    }
}

void MountRenderer::updateBreath(const Entity& e, const Visual& v, Anim& s, float dt) const {
    if (v.cabeca < 0) return;
    const BreathState& b = e.montaria.sopro;
    const BreathPhase f = b.fase;
    const bool preparo = f == BreathPhase::Preparo, jato = f == BreathPhase::Jato;
    s.mira = approach(s.mira, preparo || jato ? 1.0f : 0.0f, preparo ? 7.0f : jato ? 16.0f : 4.0f, dt);
    s.recuo = approach(s.recuo, preparo ? 1.0f : jato ? -0.45f : 0.0f, jato ? 15.0f : 6.0f, dt);
    s.mandibula = approach(s.mandibula, jato ? 1.0f : preparo ? 0.35f : 0.0f, jato ? 18.0f : 6.0f, dt);
    s.asas = approach(s.asas, (preparo || jato) && !e.montaria.voando ? 1.0f : 0.0f, preparo ? 6.0f : 4.0f, dt);
    s.treme = jato ? s.treme + dt : 0.0f;
    if (preparo || jato) {  // direção no espaço da montaria (sem o yaw do corpo)
        const float c = std::cos(e.yaw), sn = std::sin(e.yaw);
        s.dir = Vector3{b.dir.x * c - b.dir.z * sn, b.dir.y, b.dir.x * sn + b.dir.z * c};
    }
}

// Gira o osso e tudo o que pende dele em torno da base do osso (poseA_ está no espaço do modelo).
void MountRenderer::rotateBranch(const Asset& a, int osso, Quaternion q) const {
    const Vector3 base = poseA_[static_cast<size_t>(osso)].translation;
    for (int b = 0; b < a.model.boneCount; ++b) {
        int pai = b;
        while (pai >= 0 && pai != osso) pai = a.model.bones[pai].parent;
        if (pai != osso) continue;
        Transform& t = poseA_[static_cast<size_t>(b)];
        t.translation = Vector3Add(base, Vector3RotateByQuaternion(Vector3Subtract(t.translation, base), q));
        t.rotation = QuaternionMultiply(q, t.rotation);
    }
}

void MountRenderer::applyBreath(const Visual& v, const Anim& s) const {
    if (v.cabeca < 0 || poseA_.empty()) return;
    if (std::max({s.mira, std::fabs(s.recuo), s.mandibula, s.asas}) < 0.004f) return;
    const Asset& a = assets_[static_cast<size_t>(v.asset)];

    // Asas erguidas: a pose do alto da batida de voo, presa aos ombros de agora
    if (s.asas > 0.004f && v.voar >= 0) {
        sample(a.anims[v.voar], std::sin(s.treme * 9.0f) * 0.035f, poseB_);
        for (const int b : v.asas) {
            int raiz = b;  // osso da asa preso ao peito
            while (a.model.bones[raiz].parent >= 0 &&
                   std::find(v.asas.begin(), v.asas.end(), a.model.bones[raiz].parent) != v.asas.end()) {
                raiz = a.model.bones[raiz].parent;
            }
            Transform alvo = poseB_[static_cast<size_t>(b)];
            alvo.translation = Vector3Add(alvo.translation, Vector3Subtract(poseA_[static_cast<size_t>(raiz)].translation,
                                                                            poseB_[static_cast<size_t>(raiz)].translation));
            if (b != raiz) poseB_[static_cast<size_t>(b)] = alvo;  // a raiz fica para as outras medirem
            poseA_[static_cast<size_t>(b)] = lerpT(poseA_[static_cast<size_t>(b)], alvo, s.asas * 0.92f);
        }
    }

    // Pescoço: arma para trás em S no preparo e se lança à frente no jato (graus por osso)
    constexpr float kRecuo[3] = {-38.0f, -16.0f, 26.0f};
    for (size_t i = 0; i < 3; ++i) {
        if (v.pescoco[i] >= 0) rotateBranch(a, v.pescoco[i], QuaternionFromAxisAngle(Vector3{1, 0, 0}, kRecuo[i] * s.recuo * DEG2RAD));
    }
    // Cabeça na mira, com o giro repartido ao longo do pescoço
    const auto frente = [&] {
        const Quaternion q = QuaternionMultiply(poseA_[static_cast<size_t>(v.cabeca)].rotation, QuaternionInvert(a.model.bindPose[v.cabeca].rotation));
        return Vector3RotateByQuaternion(Vector3{0, 0, 1}, q);
    };
    Vector3 alvo = s.dir;
    if (s.treme > 0.0f) {  // o jato sacode a cabeça
        alvo.x += 0.022f * std::sin(s.treme * 37.0f);
        alvo.y += 0.022f * std::sin(s.treme * 29.0f + 1.0f);
        alvo = Vector3Normalize(alvo);
    }
    const Quaternion total = QuaternionSlerp(QuaternionIdentity(), QuaternionFromVector3ToVector3(frente(), alvo), std::min(1.0f, s.mira));
    constexpr float kParte[4] = {0.18f, 0.42f, 0.70f, 1.0f};  // acumulado até cada osso
    Quaternion feito = QuaternionIdentity();
    const int cadeia[4] = {v.pescoco[0], v.pescoco[1], v.pescoco[2], v.cabeca};
    for (int i = 0; i < 4; ++i) {
        if (cadeia[i] < 0) continue;
        const Quaternion ate = QuaternionSlerp(QuaternionIdentity(), total, kParte[i]);
        rotateBranch(a, cadeia[i], QuaternionMultiply(ate, QuaternionInvert(feito)));
        feito = ate;
    }
    if (v.mandibula >= 0) {
        const Quaternion q = QuaternionMultiply(poseA_[static_cast<size_t>(v.cabeca)].rotation, QuaternionInvert(a.model.bindPose[v.cabeca].rotation));
        rotateBranch(a, v.mandibula, QuaternionFromAxisAngle(Vector3RotateByQuaternion(Vector3{1, 0, 0}, q), 34.0f * DEG2RAD * s.mandibula));
    }
}

bool MountRenderer::mouth(const Entity& e, Vector3* pos, Vector3* dir) const {
    const auto it = visuais_.find(e.montaria.id);
    const auto est = estados_.find(e.id);
    if (it == visuais_.end() || est == estados_.end() || it->second.cabeca < 0 || est->second.clip < 0) return false;
    const Visual& v = it->second;
    const Anim& s = est->second;
    const Asset& a = assets_[static_cast<size_t>(v.asset)];
    pose(a, s.clip, s.t, s.anterior, s.tAnterior, s.mistura, &v, &s);
    if (ossos_.empty()) return false;
    const Matrix T = transform(v, Vector3{e.pos.x, e.pos.y, e.pos.z}, e.yaw, s);
    *pos = Vector3Transform(Vector3Transform(v.boca, ossos_[static_cast<size_t>(v.cabeca)]), T);
    *dir = Vector3{e.montaria.sopro.dir.x, e.montaria.sopro.dir.y, e.montaria.sopro.dir.z};
    return true;
}

} // namespace warlock::fe
