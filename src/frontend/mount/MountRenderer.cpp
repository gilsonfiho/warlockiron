#include "mount/MountRenderer.hpp"

#include <algorithm>
#include <cfloat>
#include <cctype>
#include <cmath>
#include <cstring>

#include "data/Json.hpp"
#include "raymath.h"
#include "render/Environment.hpp"
#include "rlgl.h"

namespace warlock::fe {
namespace {
constexpr float kFrameTime = 1.0f / 60.0f;  // a raylib amostra os clipes a 60 quadros/s
constexpr float kFade = 0.25f;
constexpr float kFadeMarcha = 0.18f;
} // namespace

Transform lerpT(const Transform& a, const Transform& b, float t) {
    return Transform{Vector3Lerp(a.translation, b.translation, t), QuaternionSlerp(a.rotation, b.rotation, t),
                     Vector3Lerp(a.scale, b.scale, t)};
}

void sample(const ModelAnimation& anim, float time, std::vector<Transform>& out) {
    const int n = anim.frameCount;
    float f = std::fmod(time / kFrameTime, static_cast<float>(n));
    if (f < 0.0f) f += static_cast<float>(n);
    const int i0 = static_cast<int>(f) % n;
    const int i1 = (i0 + 1) % n;
    const float t = f - std::floor(f);
    out.resize(static_cast<size_t>(anim.boneCount));
    for (int b = 0; b < anim.boneCount; ++b) {
        out[static_cast<size_t>(b)] = lerpT(anim.framePoses[i0][b], anim.framePoses[i1][b], t);
    }
}

namespace {
Transform sampleBone(const ModelAnimation& anim, float time, int osso) {
    const int n = anim.frameCount;
    float f = std::fmod(time / kFrameTime, static_cast<float>(n));
    if (f < 0.0f) f += static_cast<float>(n);
    const int i0 = static_cast<int>(f) % n;
    return lerpT(anim.framePoses[i0][osso], anim.framePoses[(i0 + 1) % n][osso], f - std::floor(f));
}

Matrix correcao(const MountDef& d) {
    return MatrixRotateXYZ(Vector3{d.rotacao.x * DEG2RAD, d.rotacao.y * DEG2RAD, d.rotacao.z * DEG2RAD});
}

Color rgbColor(const std::array<uint8_t, 3>& c, float a = 1.0f) {
    return Color{c[0], c[1], c[2], static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
} // namespace

namespace {
// Nomes das malhas na ordem em que a raylib 5.5 as carrega (nós com malha,
// primitivas de cada uma): "nó|malha|material" em minúsculas.
std::vector<std::string> glbMeshNames(const std::string& path) {
    std::vector<std::string> out;
    int tam = 0;
    unsigned char* d = LoadFileData(path.c_str(), &tam);
    if (!d) return out;
    uint32_t len = 0;
    if (tam > 20 && std::memcmp(d, "glTF", 4) == 0) std::memcpy(&len, d + 12, 4);
    if (len > 0 && 20 + static_cast<int64_t>(len) <= tam) {
        const Json j = Json::parse(d + 20, d + 20 + len, nullptr, false);
        if (!j.is_discarded() && j.contains("nodes") && j.contains("meshes")) {
            const Json& mats = j.value("materials", Json::array());
            for (const Json& n : j["nodes"]) {
                if (!n.contains("mesh")) continue;
                const Json& m = j["meshes"][n["mesh"].get<size_t>()];
                for (const Json& pr : m.value("primitives", Json::array())) {
                    std::string nome = n.value("name", "") + "|" + m.value("name", "") + "|";
                    if (pr.contains("material")) nome += mats[pr["material"].get<size_t>()].value("name", "");
                    for (char& c : nome) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    out.push_back(std::move(nome));
                }
            }
        }
    }
    UnloadFileData(d);
    return out;
}
} // namespace

int MountRenderer::loadAsset(const std::string& path) {
    for (size_t i = 0; i < assets_.size(); ++i) {
        if (assets_[i].path == path) return static_cast<int>(i);
    }
    if (!FileExists(path.c_str())) return -1;
    Asset a;
    a.path = path;
    a.model = LoadModel(path.c_str());
    if (a.model.meshCount <= 0) {
        UnloadModel(a.model);
        return -1;
    }
    a.anims = LoadModelAnimations(path.c_str(), &a.animCount);
    a.nomes = glbMeshNames(path);
    if (static_cast<int>(a.nomes.size()) != a.model.meshCount) a.nomes.clear();  // ordem desconhecida
    for (int i = 0; i < a.model.materialCount; ++i) {
        a.originais.push_back(a.model.materials[i].shader);
        a.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color.a = 255;
    }
    // Cor de vértice transparente vira branca (o shader da cidade recorta alfa).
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
        if (mudou && mesh.vboId && mesh.vboId[3] > 0) rlUpdateVertexBuffer(mesh.vboId[3], mesh.colors, mesh.vertexCount * 4, 0);
    }
    assets_.push_back(std::move(a));
    return static_cast<int>(assets_.size()) - 1;
}

int MountRenderer::findClip(const Asset& a, const std::string& nome) const {
    if (nome.empty()) return -1;
    for (int i = 0; i < a.animCount; ++i) {
        const std::string n = a.anims[i].name;
        // aceita "Armature|Nome" (o .glb pode prefixar o nome do esqueleto)
        if ((n == nome || (n.size() > nome.size() && n.compare(n.size() - nome.size(), nome.size(), nome) == 0 &&
                           n[n.size() - nome.size() - 1] == '|')) &&
            a.anims[i].boneCount == a.model.boneCount && a.anims[i].frameCount > 0) {
            return i;
        }
    }
    return -1;
}

void MountRenderer::load(const std::string& assetsDir, const MountDatabase& db) {
    for (const MountDef& m : db.all()) {
        Visual v;
        v.def = &m;
        v.asset = loadAsset(assetsDir + "/" + m.modelo);
        if (v.asset >= 0) {
            const Asset& a = assets_[static_cast<size_t>(v.asset)];
            v.andar = findClip(a, m.anim.andar);
            v.parado = findClip(a, m.anim.parado);
            v.correr = findClip(a, m.anim.correr);
            v.voar = findClip(a, m.anim.voar);
            v.voarRapido = findClip(a, m.anim.voarRapido);
            if (v.andar < 0) v.andar = v.parado >= 0 ? v.parado : (a.animCount > 0 ? 0 : -1);
            if (v.correr < 0) v.correr = v.andar;
            if (v.voar < 0) v.voar = v.correr;
            if (v.voarRapido < 0) v.voarRapido = v.voar;
            measure(v);
            findBreathBones(v);  // [sopro]
            for (const MountGait& g : m.marchas) {
                const int c = findClip(a, g.clipe);
                if (c < 0) TraceLog(LOG_WARNING, "MONTARIA: %s sem o clipe '%s'", m.id.c_str(), g.clipe.c_str());
                v.marchas.push_back(c >= 0 ? c : v.andar);
            }
            if (!v.marchas.empty() && !m.ossoCorpo.empty() && v.andar >= 0) {
                for (int b = 0; b < a.model.boneCount; ++b) {
                    if (m.ossoCorpo == a.model.bones[b].name) v.corpo = b;
                }
                if (v.corpo >= 0) {
                    v.corpoRef = a.anims[v.parado >= 0 ? v.parado : v.andar].framePoses[0][v.corpo];
                } else {
                    TraceLog(LOG_WARNING, "MONTARIA: %s sem o osso '%s'", m.id.c_str(), m.ossoCorpo.c_str());
                }
            }
            // [montarias] implantes: a primeira peça cujo trecho aparece no nome vale
            v.peca.assign(static_cast<size_t>(a.model.meshCount), -1);
            for (size_t mi = 0; mi < a.nomes.size(); ++mi) {
                for (size_t pi = 0; pi < m.pecas.size(); ++pi) {
                    std::string trecho = m.pecas[pi].malha;
                    for (char& c : trecho) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (!trecho.empty() && a.nomes[mi].find(trecho) != std::string::npos) {
                        v.peca[mi] = static_cast<int>(pi);
                        break;
                    }
                }
            }
        } else {
            TraceLog(LOG_WARNING, "MONTARIA: modelo '%s' não encontrado (%s)", m.modelo.c_str(), m.id.c_str());
        }
        TraceLog(LOG_INFO, "MONTARIA: %s asset=%d escala=%.3f clipes=%d,%d,%d,%d,%d", m.id.c_str(), v.asset, v.escala,
                 v.parado, v.andar, v.correr, v.voar, v.voarRapido);
        visuais_[m.id] = v;
    }
    buildWing();
}

void MountRenderer::unload() {
    for (Asset& a : assets_) {
        for (int i = 0; i < a.model.materialCount && i < static_cast<int>(a.originais.size()); ++i) {
            a.model.materials[i].shader = a.originais[static_cast<size_t>(i)];
        }
        if (a.anims) UnloadModelAnimations(a.anims, a.animCount);
        UnloadModel(a.model);
    }
    assets_.clear();
    visuais_.clear();
    estados_.clear();
    if (temAsa_) {
        asa_.materials[0].shader = asaShader_;
        UnloadModel(asa_);
        temAsa_ = false;
    }
}

void MountRenderer::setShader(Shader s) {
    shader_ = s;
    temShader_ = s.id > 0;
}

void MountRenderer::pose(const Asset& a, int clip, float t, int clipB, float tB, float peso,
                         const Visual* v, const Anim* s) const {
    const Model& m = a.model;
    if (m.boneCount <= 0 || clip < 0) {
        ossos_.clear();
        return;
    }
    sample(a.anims[clip], t, poseA_);
    if (clipB >= 0 && peso < 1.0f) {
        sample(a.anims[clipB], tB, poseB_);
        for (size_t b = 0; b < poseA_.size(); ++b) poseA_[b] = lerpT(poseB_[b], poseA_[b], peso);
    }
    if (v && s) applyBreath(*v, *s);  // [sopro]
    ossos_.resize(static_cast<size_t>(m.boneCount));
    for (int b = 0; b < m.boneCount; ++b) {
        const Transform& bind = m.bindPose[b];
        const Transform& out = poseA_[static_cast<size_t>(b)];
        const Quaternion invRot = QuaternionInvert(bind.rotation);
        const Vector3 invTrans = Vector3RotateByQuaternion(Vector3Negate(bind.translation), invRot);
        const Vector3 invScale = Vector3Divide(Vector3One(), bind.scale);
        const Vector3 tr = Vector3Add(Vector3RotateByQuaternion(Vector3Multiply(out.scale, invTrans), out.rotation),
                                      out.translation);
        const Quaternion rot = QuaternionMultiply(out.rotation, invRot);
        const Vector3 sc = Vector3Multiply(out.scale, invScale);
        ossos_[static_cast<size_t>(b)] = MatrixMultiply(MatrixMultiply(QuaternionToMatrix(rot), MatrixTranslate(tr.x, tr.y, tr.z)),
                                                        MatrixScale(sc.x, sc.y, sc.z));
    }
}

void MountRenderer::skin(const Asset& a) const {
    if (ossos_.empty()) return;
    const size_t nb = ossos_.size();
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        Mesh& mesh = a.model.meshes[mi];
        if (!mesh.boneIds || !mesh.boneWeights || !mesh.animVertices) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            const Vector3 p{mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]};
            const Vector3 n = mesh.normals ? Vector3{mesh.normals[v * 3], mesh.normals[v * 3 + 1], mesh.normals[v * 3 + 2]}
                                           : Vector3{0, 1, 0};
            Vector3 pv{0, 0, 0}, pn{0, 0, 0};
            float total = 0.0f;
            for (int j = 0; j < 4; ++j) {
                const float w = mesh.boneWeights[v * 4 + j];
                const unsigned b = mesh.boneIds[v * 4 + j];
                if (w <= 0.0f || b >= nb) continue;
                const Matrix& M = ossos_[b];
                pv.x += (M.m0 * p.x + M.m4 * p.y + M.m8 * p.z + M.m12) * w;
                pv.y += (M.m1 * p.x + M.m5 * p.y + M.m9 * p.z + M.m13) * w;
                pv.z += (M.m2 * p.x + M.m6 * p.y + M.m10 * p.z + M.m14) * w;
                pn.x += (M.m0 * n.x + M.m4 * n.y + M.m8 * n.z) * w;
                pn.y += (M.m1 * n.x + M.m5 * n.y + M.m9 * n.z) * w;
                pn.z += (M.m2 * n.x + M.m6 * n.y + M.m10 * n.z) * w;
                total += w;
            }
            if (total <= 0.0f) {
                pv = p;
                pn = n;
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
        rlUpdateVertexBuffer(mesh.vboId[0], mesh.animVertices, mesh.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
        if (mesh.animNormals) {
            rlUpdateVertexBuffer(mesh.vboId[2], mesh.animNormals, mesh.vertexCount * 3 * static_cast<int>(sizeof(float)), 0);
        }
    }
}

// Escala pelo comprimento (eixo Z) da pose de andar e põe as patas em y = 0.
void MountRenderer::measure(Visual& v) {
    const Asset& a = assets_[static_cast<size_t>(v.asset)];
    pose(a, v.andar, 0.0f, -1, 0.0f, 1.0f);
    skin(a);
    const Matrix base = MatrixMultiply(a.model.transform, correcao(*v.def));
    BoundingBox box{{FLT_MAX, FLT_MAX, FLT_MAX}, {-FLT_MAX, -FLT_MAX, -FLT_MAX}};
    for (int mi = 0; mi < a.model.meshCount; ++mi) {
        const Mesh& mesh = a.model.meshes[mi];
        const float* src = mesh.animVertices && !ossos_.empty() ? mesh.animVertices : mesh.vertices;
        for (int i = 0; i < mesh.vertexCount; ++i) {
            const Vector3 p = Vector3Transform(Vector3{src[i * 3], src[i * 3 + 1], src[i * 3 + 2]}, base);
            box.min = Vector3Min(box.min, p);
            box.max = Vector3Max(box.max, p);
        }
    }
    // maior medida no plano (comprimento do focinho à cauda ou envergadura)
    const float comp = std::max(box.max.z - box.min.z, box.max.x - box.min.x);
    v.escala = comp > 1e-4f ? v.def->comprimento / comp : 1.0f;
    v.offsetY = -box.min.y * v.escala;
    // sela presa a um osso (ex.: tronco do dragão): posição dele na pose medida
    if (v.def->ossoSela == "centro") {  // centro da caixa da pose (corpo entre as asas)
        v.selaOsso = Vector3{(box.min.x + box.max.x) * 0.5f * v.escala, (box.min.y + box.max.y) * 0.5f * v.escala + v.offsetY,
                             (box.min.z + box.max.z) * 0.5f * v.escala};
    } else if (!v.def->ossoSela.empty()) {
        for (int b = 0; b < a.model.boneCount && b < static_cast<int>(poseA_.size()); ++b) {
            if (v.def->ossoSela == a.model.bones[b].name) {
                const Vector3 q = Vector3Transform(poseA_[static_cast<size_t>(b)].translation, base);
                v.selaOsso = Vector3{q.x * v.escala, q.y * v.escala + v.offsetY, q.z * v.escala};
                break;
            }
        }
    }
}

Matrix MountRenderer::bodyLean(const Anim& s) {
    return MatrixMultiply(MatrixRotateX(-s.empina), MatrixRotateZ(s.curva));
}

Matrix MountRenderer::transform(const Visual& v, Vector3 pos, float yaw, const Anim& s) const {
    const Asset& a = assets_[static_cast<size_t>(v.asset)];
    return MatrixMultiply(MatrixMultiply(a.model.transform, correcao(*v.def)),
                          MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(v.escala, v.escala, v.escala), bodyLean(s)),
                                                        MatrixRotateY(yaw)),
                                         MatrixTranslate(pos.x, pos.y + v.offsetY, pos.z)));
}

float MountRenderer::clipLength(const Visual& v, int clip) const {
    if (clip < 0) return 1.0f;
    return static_cast<float>(assets_[static_cast<size_t>(v.asset)].anims[clip].frameCount) * kFrameTime;
}

// [montarias] Marchas: a velocidade escolhe o clipe e o ritmo acompanha o chão.
// No salto, a montaria segura a passada e o corpo segue o arco.
int MountRenderer::updateGait(const Visual& v, const Entity& e, Anim& s, float dt, float& ritmo) const {
    const MountDef& d = *v.def;
    const float vel = e.velocidadeAtual;
    const bool salto = !e.noChao && !e.montaria.voando;
    int alvo = v.parado >= 0 ? v.parado : v.andar;
    float inclina = 0.0f;
    if (e.montaria.voando) {
        s.marcha = -1;
        alvo = vel > d.velocidadeVoo * 1.05f ? v.voarRapido : v.voar;
    } else if (vel < 0.3f && !salto) {
        s.marcha = -1;
    } else {
        if (!salto || s.marcha < 0) s.marcha = chooseGait(d, vel, s.marcha);
        const MountGait& g = d.marchas[static_cast<size_t>(s.marcha)];
        alvo = v.marchas[static_cast<size_t>(s.marcha)];
        ritmo = salto ? 0.35f : gaitRate(g, vel);
        inclina = g.inclinacao * DEG2RAD;
    }
    // curva: quanto mais rápido e fechado, mais o corpo cai para dentro
    float giro = 0.0f;
    if (s.temYaw && dt > 1e-5f) giro = std::remainder(e.yaw - s.yaw, 2.0f * PI) / dt;
    s.yaw = e.yaw;
    s.temYaw = true;
    const float curva = e.montaria.voando ? 0.0f : std::clamp(-giro * vel * 0.010f, -0.21f, 0.21f);
    const float empina = salto ? std::clamp(e.vel.y * 0.035f, -0.22f, 0.26f) : 0.0f;
    s.curva += (curva - s.curva) * (1.0f - std::exp(-6.0f * dt));
    s.empina += (empina - s.empina) * (1.0f - std::exp(-9.0f * dt));
    s.inclina += (inclina - s.inclina) * (1.0f - std::exp(-5.0f * dt));
    return alvo;
}

void MountRenderer::update(const Entity& e, float dt) {
    if (!e.montaria.ativa()) {
        estados_.erase(e.id);
        return;
    }
    auto it = visuais_.find(e.montaria.id);
    if (it == visuais_.end() || it->second.asset < 0) return;
    const Visual& v = it->second;
    const MountDef& d = *v.def;
    Anim& s = estados_[e.id];
    const float vel = e.velocidadeAtual;
    int alvo;
    float ritmo = d.ritmo;
    if (!v.marchas.empty()) {
        alvo = updateGait(v, e, s, dt, ritmo);
    } else if (e.montaria.voando) {
        alvo = vel > d.velocidadeVoo * 1.05f ? v.voarRapido : v.voar;
    } else if (vel < 0.3f) {
        alvo = v.parado >= 0 ? v.parado : v.andar;
        if (v.parado < 0) ritmo = 0.0f;  // sem clipe parado: congela o passo
    } else if (vel > d.velocidade * 1.15f) {
        alvo = v.correr;
        ritmo *= std::clamp(vel / (d.velocidade * d.multCorrida), 0.6f, 1.4f);
    } else {
        alvo = v.andar;
        ritmo *= std::clamp(vel / d.velocidade, 0.5f, 1.3f);
    }
    // com marchas, uma troca só começa quando a anterior termina: na arrancada passam
    // três em menos de um segundo e cortar no meio daria um tranco
    const bool emTroca = !v.marchas.empty() && s.clip >= 0 && s.mistura < 1.0f;
    if (alvo != s.clip && !emTroca) {
        s.anterior = s.clip;
        s.tAnterior = s.t;
        // entre marchas a passada continua do mesmo ponto do ciclo
        const auto ehMarcha = [&](int c) { return std::find(v.marchas.begin(), v.marchas.end(), c) != v.marchas.end(); };
        if (s.clip >= 0 && ehMarcha(s.clip) && ehMarcha(alvo)) s.t *= clipLength(v, alvo) / clipLength(v, s.clip);
        s.clip = alvo;
        s.mistura = s.anterior >= 0 ? 0.0f : 1.0f;
        if (v.parado < 0 && alvo == v.andar && s.anterior == v.andar) s.mistura = 1.0f;
    }
    s.t += dt * ritmo;
    // na troca de marcha o clipe antigo anda na fase do novo, para as patas não se embaralharem
    if (!v.marchas.empty() && s.anterior >= 0) s.tAnterior += dt * ritmo * clipLength(v, s.anterior) / clipLength(v, s.clip);
    else s.tAnterior += dt * d.ritmo;
    s.mistura = std::min(1.0f, s.mistura + dt / (v.marchas.empty() ? kFade : kFadeMarcha));
    const float bater = e.montaria.voando ? (vel > d.velocidadeVoo * 1.05f ? 7.5f : 5.0f) : 0.0f;
    s.bater += dt * bater;
    updateBreath(e, v, s, dt);  // [sopro]
}

void MountRenderer::drawVisual(const Visual& v, const Anim& s, Vector3 pos, float yaw, bool noAr, float velocidade,
                               Environment* env) const {
    (void)velocidade;
    const Asset& a = assets_[static_cast<size_t>(v.asset)];
    pose(a, s.clip, s.t, s.anterior, s.tAnterior, s.mistura, &v, &s);
    skin(a);
    const Matrix T = transform(v, pos, yaw, s);
    const Color tinta = rgbColor(v.def->tinta);
    for (int i = 0; i < a.model.meshCount; ++i) {
        const int mi = a.model.meshMaterial ? a.model.meshMaterial[i] : 0;
        Material& mat = a.model.materials[mi];
        mat.shader = temShader_ ? shader_ : a.originais[static_cast<size_t>(mi)];
        const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        const int pi = i < static_cast<int>(v.peca.size()) ? v.peca[static_cast<size_t>(i)] : -1;
        const MountPart* pc = pi >= 0 ? &v.def->pecas[static_cast<size_t>(pi)] : nullptr;
        if (pc && pc->temCor) {
            // cor própria da peça (cromo, carbono, neon): ignora a textura de pintura
            const Color c = rgbColor(pc->cor);
            mat.maps[MATERIAL_MAP_DIFFUSE].color = ColorTint(Color{255, 255, 255, 255}, c);
        } else {
            mat.maps[MATERIAL_MAP_DIFFUSE].color = ColorTint(original, tinta);
        }
        const Texture2D tex = mat.maps[MATERIAL_MAP_DIFFUSE].texture;
        if (pc && pc->temCor && tex.id > 0) {
            // textura branca 1x1 da raylib: a cor da peça vale sozinha
            mat.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        }
        if (env && pc) env->setEmissive(pc->emissivo);
        DrawMesh(a.model.meshes[i], mat, T);
        if (env && pc) env->setEmissive(0.0f);
        mat.maps[MATERIAL_MAP_DIFFUSE].texture = tex;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
    }
    if (v.def->asas) drawWings(v, s, pos, yaw, noAr);
}

void MountRenderer::draw(const Entity& e, Environment* env) const {
    if (!e.montaria.ativa()) return;
    auto it = visuais_.find(e.montaria.id);
    if (it == visuais_.end() || it->second.asset < 0) return;
    const Visual& v = it->second;
    Anim s;
    if (auto st = estados_.find(e.id); st != estados_.end()) s = st->second;
    if (s.clip < 0) s.clip = v.parado >= 0 ? v.parado : v.andar;
    const Vector3 pos{e.pos.x, e.pos.y, e.pos.z};
    drawVisual(v, s, pos, e.yaw, e.montaria.voando, e.velocidadeAtual, env);
    // brilho (neon ou runas) sob a montaria e luz dinâmica
    const auto& b = v.def->brilho;
    if (b[0] + b[1] + b[2] > 0) {
        const float t = static_cast<float>(GetTime());
        const float puls = 0.55f + 0.25f * std::sin(t * 3.0f);
        const float r = v.def->comprimento * 0.45f;
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircle3D(Vector3{pos.x, 0.03f, pos.z}, r, Vector3{1, 0, 0}, 90.0f, rgbColor(b, puls));
        DrawCircle3D(Vector3{pos.x, 0.03f, pos.z}, r * 0.7f, Vector3{1, 0, 0}, 90.0f, rgbColor(b, puls * 0.7f));
        EndBlendMode();
        rlEnableDepthMask();
        (void)env;
    }
}

void MountRenderer::drawStatic(const std::string& id, Vector3 pos, float yaw, float tempo, Environment* env) const {
    auto it = visuais_.find(id);
    if (it == visuais_.end() || it->second.asset < 0) return;
    const Visual& v = it->second;
    Anim s;
    s.clip = v.parado >= 0 ? v.parado : v.andar;
    s.t = v.parado >= 0 ? tempo : 0.0f;
    drawVisual(v, s, pos, yaw, false, 0.0f, env);
}

Vector2 MountRenderer::riderLean(const Entity& e) const {
    const auto st = estados_.find(e.id);
    if (st == estados_.end()) return Vector2{0.0f, 0.0f};
    return Vector2{st->second.inclina - st->second.empina * 0.5f, st->second.curva};
}

Vector3 MountRenderer::seatPosition(const Entity& e) const {
    Vector3 p{e.pos.x, e.pos.y, e.pos.z};
    auto it = visuais_.find(e.montaria.id);
    if (it == visuais_.end()) return p;
    const Visual& v = it->second;
    Vec3 s = v.def->sela + Vec3{v.selaOsso.x, v.selaOsso.y, v.selaOsso.z};
    const auto est = estados_.find(e.id);
    const bool acompanha = v.corpo >= 0 && est != estados_.end() && est->second.clip >= 0;
    if (acompanha) {
        // a sela segue o tronco: vai junto com o dorso na passada, na curva e no salto
        const Anim& an = est->second;
        const Asset& a = assets_[static_cast<size_t>(v.asset)];
        Transform t = sampleBone(a.anims[an.clip], an.t, v.corpo);
        if (an.anterior >= 0 && an.mistura < 1.0f) t = lerpT(sampleBone(a.anims[an.anterior], an.tAnterior, v.corpo), t, an.mistura);
        const Matrix base = MatrixMultiply(a.model.transform, correcao(*v.def));
        const Matrix inv = MatrixInvert(base);
        Vector3 q = Vector3Transform(Vector3{s.x / v.escala, (s.y - v.offsetY) / v.escala, s.z / v.escala}, inv);
        q = Vector3RotateByQuaternion(Vector3Subtract(q, v.corpoRef.translation), QuaternionInvert(v.corpoRef.rotation));
        q = Vector3Add(Vector3RotateByQuaternion(q, t.rotation), t.translation);
        q = Vector3Transform(Vector3Scale(Vector3Transform(q, base), v.escala), bodyLean(an));
        s = Vec3{q.x, q.y + v.offsetY, q.z};
    }
    const float c = std::cos(e.yaw), sn = std::sin(e.yaw);
    // mesma rotação de MatrixRotateY(yaw): x' = x cos + z sin, z' = -x sin + z cos
    p.x += s.x * c + s.z * sn;
    p.z += -s.x * sn + s.z * c;
    p.y += s.y;
    // balanço do passo
    if (acompanha) return p;
    if (auto st = estados_.find(e.id); st != estados_.end() && e.velocidadeAtual > 0.3f && !e.montaria.voando) {
        p.y += 0.04f * std::sin(st->second.t * 12.0f);
    } else if (e.montaria.voando) {
        if (st != estados_.end()) p.y += 0.08f * std::sin(st->second.bater * 2.0f * PI / 1.0f);
    }
    return p;
}

// Asa de penas: bordo de ataque ao longo de +X (raiz na origem), penas
// apontando para trás (-Z). Cores do creme da raiz ao dourado das pontas.
void MountRenderer::buildWing() {
    struct Pena { float x, comp, larg, ang; };
    std::vector<Pena> penas;
    const int primarias = 9;
    for (int i = 0; i < 14; ++i) {  // secundárias ao longo do braço
        const float x = 0.08f + i * 0.085f;
        penas.push_back({x, 0.55f + 0.03f * i, 0.19f, -0.05f * i / 14.0f});
    }
    for (int i = 0; i < primarias; ++i) {  // primárias na ponta, abertas em leque
        const float k = static_cast<float>(i) / (primarias - 1);
        penas.push_back({1.25f + k * 0.55f, 0.95f - 0.3f * k, 0.17f, -0.15f - 0.9f * k});
    }
    for (int i = 0; i < 16; ++i) {  // coberteiras (camada curta por cima)
        const float x = 0.05f + i * 0.11f;
        penas.push_back({x, 0.3f - 0.08f * (i / 16.0f), 0.2f, -0.25f * i / 16.0f});
    }
    const int nq = static_cast<int>(penas.size());
    Mesh m{};
    m.vertexCount = nq * 5;
    m.triangleCount = nq * 3;
    m.vertices = static_cast<float*>(MemAlloc(sizeof(float) * 3 * m.vertexCount));
    m.normals = static_cast<float*>(MemAlloc(sizeof(float) * 3 * m.vertexCount));
    m.texcoords = static_cast<float*>(MemAlloc(sizeof(float) * 2 * m.vertexCount));
    m.colors = static_cast<unsigned char*>(MemAlloc(4 * m.vertexCount));
    m.indices = static_cast<unsigned short*>(MemAlloc(sizeof(unsigned short) * 3 * m.triangleCount));
    for (int q = 0; q < nq; ++q) {
        const Pena& p = penas[static_cast<size_t>(q)];
        const bool cobertura = q >= nq - 16;
        const float y = cobertura ? 0.025f : 0.0f;
        const float dx = std::sin(p.ang), dz = -std::cos(p.ang);  // direção da pena
        const float px = -dz, pz = dx;                              // perpendicular
        const float meia = p.larg * 0.5f;
        // haste: base (2 vértices), meio largo (2), ponta arredondada (1)
        const Vector3 v[5] = {
            {p.x - px * meia * 0.6f, y, -px * 0 - pz * meia * 0.6f},
            {p.x + px * meia * 0.6f, y, pz * meia * 0.6f},
            {p.x - px * meia + dx * p.comp * 0.7f, y - 0.06f, -pz * meia + dz * p.comp * 0.7f},
            {p.x + px * meia + dx * p.comp * 0.7f, y - 0.06f, pz * meia + dz * p.comp * 0.7f},
            {p.x + dx * p.comp, y - 0.16f, dz * p.comp},
        };
        for (int k = 0; k < 5; ++k) {
            const int vi = q * 5 + k;
            m.vertices[vi * 3] = v[k].x;
            m.vertices[vi * 3 + 1] = v[k].y;
            m.vertices[vi * 3 + 2] = v[k].z;
            m.normals[vi * 3] = 0.0f;
            m.normals[vi * 3 + 1] = 1.0f;
            m.normals[vi * 3 + 2] = 0.0f;
            m.texcoords[vi * 2] = 0.5f;
            m.texcoords[vi * 2 + 1] = 0.5f;
            const float ponta = k >= 2 ? (k == 4 ? 1.0f : 0.6f) : 0.0f;
            const float sombra = cobertura ? 1.0f : 0.92f;
            const float r = 255 * sombra, g = (252 - 40 * ponta) * sombra, b = (240 - 90 * ponta) * sombra;
            m.colors[vi * 4] = static_cast<unsigned char>(r);
            m.colors[vi * 4 + 1] = static_cast<unsigned char>(g);
            m.colors[vi * 4 + 2] = static_cast<unsigned char>(b);
            m.colors[vi * 4 + 3] = 255;
        }
        const unsigned short b0 = static_cast<unsigned short>(q * 5);
        const unsigned short tri[9] = {b0, static_cast<unsigned short>(b0 + 2), static_cast<unsigned short>(b0 + 1),
                                       static_cast<unsigned short>(b0 + 1), static_cast<unsigned short>(b0 + 2),
                                       static_cast<unsigned short>(b0 + 3), static_cast<unsigned short>(b0 + 2),
                                       static_cast<unsigned short>(b0 + 4), static_cast<unsigned short>(b0 + 3)};
        for (int k = 0; k < 9; ++k) m.indices[q * 9 + k] = tri[k];
    }
    UploadMesh(&m, false);
    asa_ = LoadModelFromMesh(m);
    asaShader_ = asa_.materials[0].shader;
    temAsa_ = true;
}

void MountRenderer::drawWings(const Visual& v, const Anim& s, Vector3 pos, float yaw, bool noAr) const {
    if (!temAsa_) return;
    const float c = v.def->comprimento;
    // raiz das asas: logo à frente da sela, um pouco acima
    const Vec3 sela = v.def->sela;
    const float escalaAsa = c * 0.62f;
    Material& mat = asa_.materials[0];
    if (temShader_) mat.shader = shader_;
    rlDisableBackfaceCulling();
    for (int lado = -1; lado <= 1; lado += 2) {
        float abre, gira;
        if (noAr) {
            const float f = std::sin(s.bater * 2.0f * PI);
            abre = 0.12f + 0.55f * f;  // rad acima da horizontal
            gira = 0.05f;
        } else {
            abre = -0.35f;  // dobradas ao longo do corpo
            gira = 1.25f;   // apontando para trás
        }
        Matrix M = MatrixScale(escalaAsa, escalaAsa, escalaAsa);
        M = MatrixMultiply(M, MatrixRotateY(gira));
        M = MatrixMultiply(M, MatrixRotateZ(abre));
        if (lado < 0) M = MatrixMultiply(M, MatrixScale(-1.0f, 1.0f, 1.0f));
        M = MatrixMultiply(M, MatrixTranslate(0.16f * lado, sela.y + 0.12f, sela.z + c * 0.16f));
        M = MatrixMultiply(M, MatrixRotateY(yaw));
        M = MatrixMultiply(M, MatrixTranslate(pos.x, pos.y, pos.z));
        DrawMesh(asa_.meshes[0], mat, M);
    }
    rlEnableBackfaceCulling();
}

} // namespace warlock::fe
