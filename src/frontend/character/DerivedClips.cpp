#include "character/DerivedClips.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#include <nlohmann/json.hpp>

#include "raymath.h"

namespace warlock::fe {
namespace {

constexpr float kFrameTime = 0.017f;  // a raylib amostra os clipes glTF a cada 17 ms

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float curve(const std::string& c, float t) {
    if (c == "entrada") return t * t * t;
    if (c == "saida") return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    return t;
}

int findClip(const ModelAnimation* a, int n, const Model& m, const std::string& nome) {
    for (int i = 0; i < n; ++i) {
        if (nome == a[i].name && a[i].boneCount == m.boneCount && a[i].frameCount > 0) return i;
    }
    return -1;
}

int findBoneAny(const Model& m, const std::vector<std::string>& nomes) {
    for (const std::string& nome : nomes) {
        for (int b = 0; b < m.boneCount; ++b) {
            if (nome == m.bones[b].name) return b;
        }
    }
    return -1;
}

Transform sample(const ModelAnimation& a, int bone, float frac) {
    const float f = std::clamp(frac, 0.0f, 1.0f) * static_cast<float>(a.frameCount - 1);
    const int i0 = static_cast<int>(f);
    const int i1 = std::min(i0 + 1, a.frameCount - 1);
    const float t = f - static_cast<float>(i0);
    const Transform& p = a.framePoses[i0][bone];
    const Transform& q = a.framePoses[i1][bone];
    return Transform{Vector3Lerp(p.translation, q.translation, t), QuaternionSlerp(p.rotation, q.rotation, t),
                     Vector3Lerp(p.scale, q.scale, t)};
}

float envelope(const BoneKick& k, float fase) {
    if (k.pulsos > 1) {
        // vários picos entre inicio e fim (rajada): cada pulso sobe rápido e desce
        if (fase <= k.inicio || fase >= k.fim) return 0.0f;
        const float u = (fase - k.inicio) / (k.fim - k.inicio) * static_cast<float>(k.pulsos);
        const float f = u - std::floor(u);
        return f < 0.25f ? smooth(f / 0.25f) : 1.0f - smooth((f - 0.25f) / 0.75f);
    }
    if (fase <= k.inicio || fase >= k.fim) return 0.0f;
    if (fase < k.pico) return smooth((fase - k.inicio) / std::max(1e-4f, k.pico - k.inicio));
    return 1.0f - smooth((fase - k.pico) / std::max(1e-4f, k.fim - k.pico));
}

}  // namespace

std::vector<ClipRecipe> loadClipRecipes(const std::string& jsonPath) {
    std::vector<ClipRecipe> out;
    std::ifstream in(jsonPath);
    if (!in) return out;
    nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.contains("clipes")) return out;
    for (const auto& c : j["clipes"]) {
        ClipRecipe r;
        r.id = c.value("id", std::string());
        for (const auto& t : c.value("trechos", nlohmann::json::array())) {
            ClipSegment s;
            s.clip = t.value("clip", std::string());
            s.de = t.value("de", 0.0f);
            s.ate = t.value("ate", 1.0f);
            s.duracao = t.value("duracao", 0.3f);
            s.curva = t.value("curva", std::string("linear"));
            r.trechos.push_back(s);
        }
        for (const auto& g : c.value("giros", nlohmann::json::array())) {
            BoneKick k;
            if (g.contains("osso")) {
                if (g["osso"].is_array()) {
                    for (const auto& n : g["osso"]) k.ossos.push_back(n.get<std::string>());
                } else {
                    k.ossos.push_back(g["osso"].get<std::string>());
                }
            }
            const std::string eixo = g.value("eixo", std::string("x"));
            k.eixo = eixo.empty() ? 'x' : eixo[0];
            k.graus = g.value("graus", 0.0f);
            const auto fase = g.value("fase", std::vector<float>{0.0f, 0.5f, 1.0f});
            if (fase.size() == 3) {
                k.inicio = fase[0];
                k.pico = fase[1];
                k.fim = fase[2];
            }
            k.pulsos = g.value("pulsos", 1);
            r.giros.push_back(k);
        }
        if (!r.id.empty() && !r.trechos.empty()) out.push_back(std::move(r));
    }
    return out;
}

void appendDerivedClips(ModelAnimation*& anims, int& count, const Model& model,
                        const std::vector<ClipRecipe>& recipes) {
    if (!anims || count <= 0 || model.boneCount <= 0) return;
    std::vector<ModelAnimation> novos;
    for (const ClipRecipe& r : recipes) {
        if (findClip(anims, count, model, r.id) >= 0) continue;  // o modelo já traz um clipe com esse nome
        std::vector<int> src;
        bool ok = true;
        float total = 0.0f;
        for (const ClipSegment& s : r.trechos) {
            const int i = findClip(anims, count, model, s.clip);
            if (i < 0) ok = false;
            src.push_back(i);
            total += s.duracao;
        }
        if (!ok || total <= 0.0f) continue;
        std::vector<int> ossos;
        for (const BoneKick& k : r.giros) ossos.push_back(findBoneAny(model, k.ossos));

        ModelAnimation a{};
        a.boneCount = model.boneCount;
        a.frameCount = std::max(2, static_cast<int>(std::round(total / kFrameTime)));
        a.bones = static_cast<BoneInfo*>(RL_MALLOC(sizeof(BoneInfo) * static_cast<size_t>(model.boneCount)));
        std::memcpy(a.bones, anims[src[0]].bones, sizeof(BoneInfo) * static_cast<size_t>(model.boneCount));
        a.framePoses = static_cast<Transform**>(RL_MALLOC(sizeof(Transform*) * static_cast<size_t>(a.frameCount)));
        std::strncpy(a.name, r.id.c_str(), sizeof(a.name) - 1);
        for (int f = 0; f < a.frameCount; ++f) {
            a.framePoses[f] = static_cast<Transform*>(RL_MALLOC(sizeof(Transform) * static_cast<size_t>(model.boneCount)));
            const float fase = static_cast<float>(f) / static_cast<float>(a.frameCount - 1);
            // trecho que cobre esta fase
            float acc = 0.0f;
            size_t si = 0;
            for (; si + 1 < r.trechos.size(); ++si) {
                if (fase * total < acc + r.trechos[si].duracao) break;
                acc += r.trechos[si].duracao;
            }
            const ClipSegment& s = r.trechos[si];
            const float u = std::clamp((fase * total - acc) / s.duracao, 0.0f, 1.0f);
            const float frac = s.de + (s.ate - s.de) * curve(s.curva, u);
            for (int b = 0; b < model.boneCount; ++b) a.framePoses[f][b] = sample(anims[src[si]], b, frac);
            for (size_t g = 0; g < r.giros.size(); ++g) {
                const BoneKick& k = r.giros[g];
                if (ossos[g] < 0) continue;
                const float peso = envelope(k, fase);
                if (peso <= 0.0f) continue;
                const Vector3 eixo = k.eixo == 'y' ? Vector3{0, 1, 0} : k.eixo == 'z' ? Vector3{0, 0, 1} : Vector3{1, 0, 0};
                const Quaternion q = QuaternionFromAxisAngle(eixo, k.graus * DEG2RAD * peso);
                Transform& t = a.framePoses[f][ossos[g]];
                t.rotation = QuaternionNormalize(QuaternionMultiply(t.rotation, q));
            }
        }
        novos.push_back(a);
    }
    if (novos.empty()) return;
    auto* nova = static_cast<ModelAnimation*>(RL_MALLOC(sizeof(ModelAnimation) * (static_cast<size_t>(count) + novos.size())));
    std::memcpy(nova, anims, sizeof(ModelAnimation) * static_cast<size_t>(count));
    for (size_t i = 0; i < novos.size(); ++i) nova[count + static_cast<int>(i)] = novos[i];
    RL_FREE(anims);
    anims = nova;
    count += static_cast<int>(novos.size());
}

}  // namespace warlock::fe
