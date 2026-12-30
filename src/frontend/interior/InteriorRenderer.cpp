#include "interior/InteriorRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Convert.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

constexpr float kAlcancePorta = 70.0f;  // m: além disso a porta não é desenhada

Color cor(const Rgb& c) { return Color{c.r, c.g, c.b, 255}; }

Color escurece(Color c, float k) {
    return Color{static_cast<unsigned char>(c.r * k), static_cast<unsigned char>(c.g * k), static_cast<unsigned char>(c.b * k), 255};
}

// Caixa de tamanho `t` com o centro em `c`, no espaço de um objeto em `pe` girado `yaw`.
Matrix caixa(Vector3 c, Vector3 t, const Vec3& pe, float yaw) {
    const Matrix local = MatrixMultiply(MatrixScale(t.x, t.y, t.z), MatrixTranslate(c.x, c.y, c.z));
    return MatrixMultiply(MatrixMultiply(local, MatrixRotateY(yaw)), MatrixTranslate(pe.x, pe.y, pe.z));
}

struct Quad {
    Vector3 a, b, c, d;  // anti-horário visto de dentro da sala
    Vector3 n;
    float u, v;          // tamanho em metros
};

Mesh malha(const std::vector<Quad>& quads, float metros) {
    Mesh m{};
    m.triangleCount = static_cast<int>(quads.size()) * 2;
    m.vertexCount = m.triangleCount * 3;
    const size_t n = static_cast<size_t>(m.vertexCount);
    m.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(n * 3 * sizeof(float))));
    m.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(n * 3 * sizeof(float))));
    m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(n * 2 * sizeof(float))));
    size_t i = 0;
    for (const Quad& q : quads) {
        const float u = q.u / metros;
        const float v = q.v / metros;
        const Vector3 p[6] = {q.a, q.b, q.c, q.a, q.c, q.d};
        const Vector2 t[6] = {{0, v}, {u, v}, {u, 0}, {0, v}, {u, 0}, {0, 0}};
        for (int k = 0; k < 6; ++k, ++i) {
            m.vertices[i * 3] = p[k].x, m.vertices[i * 3 + 1] = p[k].y, m.vertices[i * 3 + 2] = p[k].z;
            m.normals[i * 3] = q.n.x, m.normals[i * 3 + 1] = q.n.y, m.normals[i * 3 + 2] = q.n.z;
            m.texcoords[i * 2] = t[k].x, m.texcoords[i * 2 + 1] = t[k].y;
        }
    }
    UploadMesh(&m, false);
    return m;
}

} // namespace

void InteriorRenderer::unload() {
    for (Casca& c : cascas_) {
        UnloadMesh(c.piso);
        UnloadMesh(c.parede);
        UnloadMesh(c.teto);
    }
    cascas_.clear();
    if (temMaterial_) MemFree(material_.maps);  // shader e texturas são de quem passou
    temMaterial_ = false;
    sites_.clear();
}

void InteriorRenderer::setSites(const std::vector<InteriorSite>& sites) {
    unload();
    sites_ = sites;
    material_ = LoadMaterialDefault();
    temMaterial_ = true;
    for (const InteriorSite& s : sites_) {
        const float x = s.def->largura * 0.5f;
        const float z = s.def->profundidade * 0.5f;
        const float h = s.def->altura;
        const float w = x * 2.0f;
        const float p = z * 2.0f;
        Casca c;
        c.piso = malha({{{-x, 0, z}, {x, 0, z}, {x, 0, -z}, {-x, 0, -z}, {0, 1, 0}, w, p}}, 2.5f);
        c.teto = malha({{{-x, h, -z}, {x, h, -z}, {x, h, z}, {-x, h, z}, {0, -1, 0}, w, p}}, 3.0f);
        c.parede = malha({{{x, 0, z}, {-x, 0, z}, {-x, h, z}, {x, h, z}, {0, 0, -1}, w, h},
                          {{-x, 0, -z}, {x, 0, -z}, {x, h, -z}, {-x, h, -z}, {0, 0, 1}, w, h},
                          {{x, 0, -z}, {x, 0, z}, {x, h, z}, {x, h, -z}, {-1, 0, 0}, p, h},
                          {{-x, 0, z}, {-x, 0, -z}, {-x, h, -z}, {-x, h, z}, {1, 0, 0}, p, h}},
                         4.0f);
        cascas_.push_back(c);
    }
}

std::vector<NeonSign> InteriorRenderer::signs(const std::vector<InteriorSite>& sites) {
    std::vector<NeonSign> out;
    for (const InteriorSite& s : sites) {
        NeonSign n;
        n.texto = s.def->letreiro;
        n.pos = s.porta + s.normal * 0.4f + Vec3{0.0f, 4.35f, 0.0f};
        n.normal = s.normal;
        n.largura = 7.0f;
        n.altura = 1.3f;
        n.cor = s.def->cor;
        out.push_back(n);
        for (const InteriorSign& l : s.def->letreiros) {
            NeonSign i;
            i.texto = l.texto;
            i.pos = s.toWorld(l.pos);
            i.normal = directionFromYaw(l.yaw);
            i.largura = l.largura;
            i.altura = l.altura;
            i.cor = l.cor;
            out.push_back(i);
        }
    }
    return out;
}

void InteriorRenderer::pushLights(Environment& env, const Camera3D& cam, float tempo, int dentro) const {
    if (dentro >= 0 && dentro < static_cast<int>(sites_.size())) {
        const InteriorSite& s = sites_[static_cast<size_t>(dentro)];
        for (const CityLight& l : s.def->luzes) {
            env.pushDynamicLight(toRl(s.toWorld(l.pos)), cor(l.cor), l.raio,
                                 l.intensidade * Environment::flickerAt(tempo, l.fase, l.tremor));
        }
        return;
    }
    for (const InteriorSite& s : sites_) {
        const Vector3 p = toRl(s.porta + s.normal * 1.6f + Vec3{0.0f, 3.0f, 0.0f});
        if (Vector3Distance(p, cam.position) < kAlcancePorta) env.pushDynamicLight(p, cor(s.def->cor), 9.0f, 1.6f);
    }
}

// Moldura com duas folhas de vidro aceso. `pe` = meio da soleira; yaw = para onde a porta olha.
void InteriorRenderer::drawDoor(const Vec3& pe, float yaw, Color c, Color vidro, bool destaque, CityRenderer& city,
                                Environment& env, float tempo) const {
    const Color metal{44, 48, 62, 255};
    env.setEmissive(0.05f);
    for (const float lado : {-1.0f, 1.0f}) city.drawBox(caixa({lado * 1.45f, 1.6f, -0.1f}, {0.45f, 3.2f, 0.8f}, pe, yaw), metal, env);
    city.drawBox(caixa({0.0f, 3.2f, -0.1f}, {3.35f, 0.5f, 0.8f}, pe, yaw), metal, env);
    city.drawBox(caixa({0.0f, 0.02f, 0.55f}, {2.4f, 0.04f, 1.0f}, pe, yaw), escurece(c, 0.25f), env);  // capacho
    env.setEmissive(destaque ? 0.95f : 0.6f);
    for (const float lado : {-1.0f, 1.0f}) city.drawBox(caixa({lado * 0.62f, 1.48f, 0.02f}, {1.16f, 2.92f, 0.08f}, pe, yaw), vidro, env);
    env.setEmissive(0.05f);
    for (const float lado : {-1.0f, 1.0f}) {
        city.drawBox(caixa({lado * 0.62f, 0.12f, 0.05f}, {1.16f, 0.24f, 0.1f}, pe, yaw), metal, env);
        city.drawBox(caixa({lado * 0.14f, 1.3f, 0.12f}, {0.05f, 0.8f, 0.06f}, pe, yaw), Color{210, 214, 225, 255}, env);  // puxador
    }
    env.setEmissive(destaque ? 1.7f + 0.5f * std::sin(tempo * 6.0f) : 1.4f);
    for (const float lado : {-1.0f, 1.0f}) city.drawBox(caixa({lado * 1.45f, 1.6f, 0.31f}, {0.08f, 3.1f, 0.03f}, pe, yaw), c, env);
    city.drawBox(caixa({0.0f, 3.2f, 0.31f}, {2.95f, 0.08f, 0.03f}, pe, yaw), c, env);
    env.setEmissive(0.0f);
}

void InteriorRenderer::drawDoors(const Camera3D& cam, CityRenderer& city, Environment& env, int alvo, float tempo) const {
    for (size_t i = 0; i < sites_.size(); ++i) {
        const InteriorSite& s = sites_[i];
        if (Vector3Distance(toRl(s.porta), cam.position) > kAlcancePorta) continue;
        drawDoor(s.porta, yawFromDirection(s.normal), cor(s.def->cor), Color{255, 214, 150, 255}, static_cast<int>(i) == alvo,
                 city, env, tempo);
    }
}

void InteriorRenderer::drawRoom(int i, CityRenderer& city, Environment& env, bool saida, float tempo) {
    if (i < 0 || i >= static_cast<int>(sites_.size())) return;
    const InteriorSite& s = sites_[static_cast<size_t>(i)];
    const InteriorDef& d = *s.def;
    const Casca& casca = cascas_[static_cast<size_t>(i)];
    const Matrix lugar = MatrixTranslate(s.centro.x, s.centro.y, s.centro.z);
    env.setWet(0.0f);
    env.setEmissive(0.0f);
    material_.shader = env.opaqueShader();
    auto superficie = [&](const Mesh& m, const std::string& textura, const Rgb& c) {
        material_.maps[MATERIAL_MAP_DIFFUSE].texture = city.texture(textura);
        material_.maps[MATERIAL_MAP_DIFFUSE].color = cor(c);
        DrawMesh(m, material_, lugar);
    };
    superficie(casca.piso, d.texPiso, d.corPiso);
    superficie(casca.parede, d.texParede, d.corParede);
    superficie(casca.teto, d.texTeto, d.corTeto);

    for (const InteriorBlock& b : d.blocos) {
        env.setEmissive(b.brilho);
        city.drawBox(caixa({0.0f, b.tamanho.y * 0.5f, 0.0f}, toRl(b.tamanho), s.toWorld(b.pos), 0.0f), cor(b.cor), env);
    }
    for (const InteriorProp& m : d.moveis) city.drawModel(m.modelo, toRl(s.toWorld(m.pos)), m.yaw, env, 0.06f);
    for (const InteriorCounter& b : d.balcoes) {
        const Vec3 p = s.toWorld(b.pos);
        env.setEmissive(0.05f);
        city.drawBox(caixa({0.0f, 0.5f, 0.0f}, {b.largura - 0.1f, 1.0f, 0.7f}, p, b.yaw), Color{48, 52, 68, 255}, env);
        city.drawBox(caixa({0.0f, 1.02f, 0.0f}, {b.largura, 0.07f, 0.8f}, p, b.yaw), Color{120, 126, 146, 255}, env);
        env.setEmissive(1.4f);
        city.drawBox(caixa({0.0f, 0.93f, 0.36f}, {b.largura - 0.1f, 0.05f, 0.03f}, p, b.yaw), cor(b.cor), env);
        city.drawBox(caixa({0.0f, 0.08f, 0.36f}, {b.largura - 0.1f, 0.05f, 0.03f}, p, b.yaw), cor(b.cor), env);
    }
    drawDoor(s.portaDentro(), 0.0f, cor(d.cor), Color{70, 90, 170, 255}, saida, city, env, tempo);
}

} // namespace warlock::fe
