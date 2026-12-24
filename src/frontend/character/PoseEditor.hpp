#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "raylib.h"
#include "raymath.h"

namespace warlock::fe {

// Edita uma pose em espaço do modelo: girar um osso leva os filhos junto.
class PoseEditor {
public:
    PoseEditor(const Model& m, std::vector<Transform>& pose) : m_(m), pose_(pose) {}

    Vector3 pos(int b) const { return pose_[static_cast<size_t>(b)].translation; }
    int parent(int b) const { return b >= 0 && b < m_.boneCount ? m_.bones[b].parent : -1; }
    bool under(int b, int raiz) const {
        for (int k = b; k >= 0 && k < m_.boneCount; k = m_.bones[k].parent) {
            if (k == raiz) return true;
        }
        return false;
    }
    void moveAll(Vector3 d) {
        for (Transform& t : pose_) t.translation = Vector3Add(t.translation, d);
    }
    void moveTo(int raiz, Vector3 alvo) {
        const Vector3 d = Vector3Subtract(alvo, pos(raiz));
        for (int b = 0; b < m_.boneCount; ++b) {
            if (under(b, raiz)) pose_[static_cast<size_t>(b)].translation = Vector3Add(pos(b), d);
        }
    }
    void rotate(int raiz, Vector3 eixo, float ang) {
        if (raiz < 0 || std::fabs(ang) < 1e-5f || Vector3Length(eixo) < 1e-5f) return;
        const Quaternion q = QuaternionFromAxisAngle(Vector3Normalize(eixo), ang);
        const Vector3 pivo = pos(raiz);
        for (int b = 0; b < m_.boneCount; ++b) {
            if (!under(b, raiz)) continue;
            Transform& t = pose_[static_cast<size_t>(b)];
            t.translation = Vector3Add(pivo, Vector3RotateByQuaternion(Vector3Subtract(t.translation, pivo), q));
            t.rotation = QuaternionNormalize(QuaternionMultiply(q, t.rotation));
        }
    }
    // Gira `raiz` para que a direção `de` passe a apontar para `para`.
    void align(int raiz, Vector3 de, Vector3 para) {
        de = Vector3Normalize(de);
        para = Vector3Normalize(para);
        const Vector3 eixo = Vector3CrossProduct(de, para);
        rotate(raiz, eixo, std::atan2(Vector3Length(eixo), Vector3DotProduct(de, para)));
    }
    // Dois ossos (raiz -> meio -> ponta) até o alvo, com a junta do meio para o lado de `polo`.
    void reach(int raiz, int meio, int ponta, Vector3 alvo, Vector3 polo) {
        const Vector3 a = pos(raiz);
        const float l1 = Vector3Distance(a, pos(meio)), l2 = Vector3Distance(pos(meio), pos(ponta));
        Vector3 d = Vector3Subtract(alvo, a);
        const float bruto = Vector3Length(d);
        if (l1 < 1e-5f || l2 < 1e-5f || bruto < 1e-5f) return;
        d = Vector3Scale(d, 1.0f / bruto);
        const float dist = Clamp(bruto, std::fabs(l1 - l2) * 1.01f + 1e-4f, (l1 + l2) * 0.998f);
        const Vector3 fim = Vector3Add(a, Vector3Scale(d, dist));
        polo = Vector3Normalize(Vector3Subtract(polo, Vector3Scale(d, Vector3DotProduct(polo, d))));
        const float cosA = Clamp((l1 * l1 + dist * dist - l2 * l2) / (2.0f * l1 * dist), -1.0f, 1.0f);
        const float senA = std::sqrt(std::max(0.0f, 1.0f - cosA * cosA));
        const Vector3 junta = Vector3Add(a, Vector3Scale(Vector3Add(Vector3Scale(d, cosA), Vector3Scale(polo, senA)), l1));
        const bool solta = !under(ponta, meio);  // androide: o pé é um osso à parte, não filho da canela
        const Vector3 canela = Vector3Subtract(pos(ponta), pos(meio));
        align(raiz, Vector3Subtract(pos(meio), a), Vector3Subtract(junta, a));
        align(meio, solta ? canela : Vector3Subtract(pos(ponta), pos(meio)), Vector3Subtract(fim, pos(meio)));
        if (solta) moveTo(ponta, fim);
    }

private:
    const Model& m_;
    std::vector<Transform>& pose_;
};

} // namespace warlock::fe
