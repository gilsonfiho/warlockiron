#include "traffic/TrafficRenderer.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {

namespace {
constexpr float kDistMax = 140.0f;
constexpr size_t kPontosRastro = 16;
Color cor(const Rgb& c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
// Estacionado fica com o vidro escuro: não há ninguém dentro para mostrar.
bool temMotorista(const Vehicle& v, const VehicleType& t) {
    return t.piloto.visivel && v.controle != VehicleControl::Estacionado;
}

// Os modelos de carro são só a casca: com o vidro translúcido dava para ver a
// rua através da cabine. Monta piso, forro, painel e bancos dentro da caixa dos
// vidros; o banco do motorista vem do bloco "piloto".
void desenharInterior(CityRenderer& city, Environment& env, const VehicleType& t, Vector3 pos, float yaw) {
    BoundingBox cabine{};
    if (!city.glassBounds(t.modelo, env, cabine)) return;  // van: o modelo já tem interior
    const Matrix veiculo = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(pos.x, pos.y, pos.z));
    auto bloco = [&](float x0, float x1, float y0, float y1, float z0, float z1, Color cor) {
        if (x1 <= x0 || y1 <= y0 || z1 <= z0) return;
        const Matrix caixa = MatrixMultiply(MatrixScale(x1 - x0, y1 - y0, z1 - z0),
                                            MatrixTranslate((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f));
        city.drawBox(MatrixMultiply(caixa, veiculo), cor, env);
    };
    const Color piso{38, 38, 46, 255}, forro{72, 74, 88, 255}, painel{50, 54, 68, 255};
    const Color couro{105, 68, 52, 255}, detalhe{135, 90, 66, 255};
    const float meia = cabine.max.x - 0.03f, peitoril = cabine.min.y - 0.02f, chao = 0.24f;
    const float tras = cabine.min.z + 0.06f, frente = cabine.max.z - 0.04f;
    const float bancoZ = t.piloto.assento.z - 0.20f, bancoX = std::fabs(t.piloto.assento.x);
    const float ombro = std::min(t.piloto.teto - 0.36f, peitoril + 0.16f);

    env.setEmissive(0.10f);  // a cabine não some no escuro da rua
    bloco(-meia, meia, chao - 0.05f, chao, tras, frente, piso);
    for (const float lado : {-1.0f, 1.0f}) {  // forro das portas
        const float x = lado * meia;
        bloco(x - 0.02f, x + 0.02f, chao, peitoril, tras, frente, forro);
        bloco(x - 0.04f, x + 0.04f, peitoril - 0.20f, peitoril - 0.14f, tras + 0.3f, frente - 0.4f, detalhe);
    }
    bloco(-meia, meia, chao, peitoril, frente - 0.04f, frente, painel);        // parede corta-fogo
    bloco(-meia, meia, peitoril - 0.18f, peitoril, frente - 0.30f, frente, painel);  // painel
    bloco(-0.09f, 0.09f, chao, chao + 0.22f, bancoZ, frente - 0.04f, forro);    // console central
    // Bancos da frente: assento, encosto e apoio de cabeça.
    for (const float lado : {-1.0f, 1.0f}) {
        const float x = lado * bancoX;
        bloco(x - 0.23f, x + 0.23f, chao, chao + 0.16f, bancoZ, bancoZ + 0.50f, couro);
        bloco(x - 0.23f, x + 0.23f, chao, ombro, bancoZ - 0.14f, bancoZ, couro);
        bloco(x - 0.14f, x + 0.14f, ombro - 0.20f, ombro - 0.04f, bancoZ - 0.155f, bancoZ - 0.14f, detalhe);
        bloco(x - 0.10f, x + 0.10f, ombro + 0.03f, std::min(ombro + 0.19f, t.piloto.teto - 0.06f), bancoZ - 0.12f,
              bancoZ - 0.02f, couro);
    }
    // Banco de trás e tampão sob o vidro traseiro (picape e cabines curtas não têm).
    if (bancoZ - 0.55f > tras) {
        bloco(-meia + 0.04f, meia - 0.04f, chao, chao + 0.18f, bancoZ - 0.70f, bancoZ - 0.30f, couro);
        bloco(-meia + 0.04f, meia - 0.04f, chao, peitoril + 0.06f, bancoZ - 0.82f, bancoZ - 0.70f, couro);
        bloco(-meia, meia, peitoril - 0.06f, peitoril, tras, bancoZ - 0.82f, painel);
    }
    bloco(-meia, meia, chao, peitoril, tras - 0.04f, tras, forro);
    env.setEmissive(0.0f);
}
// [farol] Estacionado fica apagado.
bool faroisAcesos(const Vehicle& v) { return v.controle != VehicleControl::Estacionado; }

// Moto tem um farol só, no meio; os demais, um de cada lado.
bool farolUnico(const VehicleType& t) { return t.piloto.visivel && t.piloto.volante <= 0.0f; }

constexpr Color kFarol{255, 236, 196, 255};
constexpr float kFachoAlcance = 13.0f;  // m à frente do para-choque

// Mancha de luz no asfalto: uma grade com o brilho calculado por vértice, com
// um foco por farol que abre e enfraquece com a distância.
void desenharFachoNoChao(const Vehicle& v, const VehicleType& t, float forca) {
    constexpr int kAo = 12, kTransv = 14;
    const Vec3 f = directionFromYaw(v.yaw);
    const Vec3 r{-f.z, 0.0f, f.x};
    const bool unico = farolUnico(t);
    const float meiaLampada = unico ? 0.0f : v.meiaLargura * 0.65f;
    const float meiaInicio = meiaLampada + 0.45f, meiaFim = meiaLampada + 2.6f;
    const Vec3 origem = v.pos + f * (v.meioComprimento * 0.98f);

    auto vertice = [&](int i, int j) {
        const float u = static_cast<float>(i) / kAo;
        const float lat = (static_cast<float>(j) / kTransv * 2.0f - 1.0f) * (meiaInicio + (meiaFim - meiaInicio) * u);
        const float sigma = 0.28f + 1.25f * u;
        auto foco = [&](float centro) {
            const float d = (lat - centro) / sigma;
            return std::exp(-d * d);
        };
        const float lados = unico ? foco(0.0f) : std::min(1.0f, foco(meiaLampada) + foco(-meiaLampada));
        const float longe = 1.0f - u;
        const float nasce = std::min(1.0f, u / 0.12f);
        const float borda = (j == 0 || j == kTransv) ? 0.0f : 1.0f;
        const Vec3 p = origem + f * (u * kFachoAlcance) + r * lat;
        const Color c = cor(Rgb{kFarol.r, kFarol.g, kFarol.b}, lados * longe * std::sqrt(longe) * nasce * borda * forca);
        rlColor4ub(c.r, c.g, c.b, c.a);
        rlVertex3f(p.x, v.pos.y + 0.035f, p.z);
    };
    for (int i = 0; i < kAo; ++i) {
        rlCheckRenderBatchLimit(kTransv * 6);
        rlBegin(RL_TRIANGLES);
        for (int j = 0; j < kTransv; ++j) {
            vertice(i, j); vertice(i + 1, j); vertice(i + 1, j + 1);
            vertice(i, j); vertice(i + 1, j + 1); vertice(i, j + 1);
        }
        rlEnd();
    }
}

// Facho de luz no ar (aparece na chuva e na névoa): faixa macia que sai da lente
// e desce até perto do chão, girada em volta do próprio eixo para olhar a câmera.
void desenharCone(Vec3 lente, Vec3 f, const Camera3D& cam, const Texture2D& facho, float chaoY, float forca) {
    constexpr float kComp = 5.5f, kIni = 0.09f, kFim = 0.95f;
    const Vector3 a{lente.x, lente.y, lente.z};
    const Vector3 b{lente.x + f.x * kComp, std::max(chaoY + 0.45f, lente.y - 0.25f), lente.z + f.z * kComp};
    const Vector3 eixo = Vector3Normalize(Vector3Subtract(b, a));
    const Vector3 ateCam = Vector3Normalize(Vector3Subtract(cam.position, a));
    Vector3 lado = Vector3CrossProduct(eixo, ateCam);
    const float perfil = Vector3Length(lado);  // de frente para a câmera a faixa fica de quina: some
    if (perfil < 0.05f) return;
    lado = Vector3Scale(lado, 1.0f / perfil);
    rlCheckRenderBatchLimit(4);
    rlSetTexture(facho.id);
    rlBegin(RL_QUADS);
    rlColor4ub(kFarol.r, kFarol.g, kFarol.b,
               static_cast<unsigned char>(std::clamp(forca * std::min(1.0f, perfil * 2.0f), 0.0f, 1.0f) * 255.0f));
    auto canto = [&](const Vector3& p, float larg, float u, float v) {
        rlTexCoord2f(u, v);
        rlVertex3f(p.x + lado.x * larg, p.y + lado.y * larg, p.z + lado.z * larg);
    };
    canto(a, -kIni, 0.0f, 0.0f);
    canto(b, -kFim, 0.0f, 1.0f);
    canto(b, kFim, 1.0f, 1.0f);
    canto(a, kIni, 1.0f, 0.0f);
    rlEnd();
    rlSetTexture(0);
}

// Do espaço do veículo (frente em +Z) para o mundo.
Vector3 noMundo(Vector3 p, Vector3 pos, float yaw) {
    const float s = std::sin(yaw), c = std::cos(yaw);
    return Vector3{pos.x + p.x * c + p.z * s, pos.y + p.y, pos.z - p.x * s + p.z * c};
}

// Acende a lente que já existe no modelo: os mesmos triângulos, um fio para fora
// da lataria, na cor da luz.
void desenharLente(const CityRenderer::Lamps& l, Vector3 pos, float yaw, bool frente, Color cor) {
    rlSetTexture(0);
    rlCheckRenderBatchLimit(static_cast<int>(l.triangulos.size()));
    rlBegin(RL_TRIANGLES);
    rlColor4ub(cor.r, cor.g, cor.b, cor.a);
    for (Vector3 p : l.triangulos) {
        p.z += frente ? 0.012f : -0.012f;
        p.x += p.x > 0.0f ? 0.006f : -0.006f;
        p = noMundo(p, pos, yaw);
        rlVertex3f(p.x, p.y, p.z);
    }
    rlEnd();
}

// Halo macio de cada lâmpada, virado para a câmera. Some de lado e por trás,
// quando a lente não está à vista.
void desenharHalos(const CityRenderer::Lamps& l, const Texture2D& halo, const Camera3D& cam, Vector3 pos, float yaw,
                   bool frente, float raio, Color cor) {
    const Vec3 f = directionFromYaw(yaw);
    const Vector3 fora = frente ? Vector3{f.x, 0, f.z} : Vector3{-f.x, 0, -f.z};
    const Vector3 olhar = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    const Vector3 dir = Vector3Normalize(Vector3CrossProduct(olhar, cam.up));
    const Vector3 cima = Vector3CrossProduct(dir, olhar);
    rlCheckRenderBatchLimit(static_cast<int>(l.centros.size()) * 4);
    rlSetTexture(halo.id);
    rlBegin(RL_QUADS);
    for (const Vector3& centro : l.centros) {
        Vector3 p = noMundo(centro, pos, yaw);
        const Vector3 ateCam = Vector3Normalize(Vector3Subtract(cam.position, p));
        const float vista = std::clamp((Vector3DotProduct(ateCam, fora) + 0.05f) / 0.45f, 0.0f, 1.0f);
        if (vista <= 0.0f) continue;
        p = Vector3Add(p, Vector3Scale(ateCam, 0.25f));  // à frente da lataria, para não ser cortado por ela
        rlColor4ub(cor.r, cor.g, cor.b, static_cast<unsigned char>(static_cast<float>(cor.a) * vista));
        const float lado[4][2] = {{-1, 1}, {-1, -1}, {1, -1}, {1, 1}};
        for (const auto& c : lado) {
            const Vector3 v = Vector3Add(p, Vector3Add(Vector3Scale(dir, c[0] * raio), Vector3Scale(cima, c[1] * raio)));
            rlTexCoord2f(c[0] * 0.5f + 0.5f, 0.5f - c[1] * 0.5f);
            rlVertex3f(v.x, v.y, v.z);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// Neon sob o chassi: a luz acompanha a sombra do veículo e morre aos poucos em
// volta dela, com os cantos arredondados.
void desenharNeon(Vector3 pos, float yaw, float meiaLargura, float meioComprimento, float sobra, Color cor) {
    constexpr int kAneis = 6, kVoltas = 32;
    const float raioCanto = meiaLargura * 0.7f;
    auto vertice = [&](int anel, int volta) {
        // Contorno de retângulo arredondado que cresce do miolo até `sobra` para fora.
        const float u = static_cast<float>(anel) / kAneis;
        const float a = (static_cast<float>(volta % kVoltas) + 0.5f) / kVoltas * 2.0f * PI;
        const float sx = std::cos(a) < 0.0f ? -1.0f : 1.0f, sz = std::sin(a) < 0.0f ? -1.0f : 1.0f;
        const float r = (raioCanto + sobra) * u;
        const Vector3 p = noMundo(Vector3{sx * (meiaLargura - raioCanto) + std::cos(a) * r, 0.0f,
                                          sz * (meioComprimento - raioCanto) + std::sin(a) * r}, pos, yaw);
        const float k = 1.0f - u;
        rlColor4ub(cor.r, cor.g, cor.b, static_cast<unsigned char>(static_cast<float>(cor.a) * k * k * (3.0f - 2.0f * k)));
        rlVertex3f(p.x, p.y, p.z);
    };
    rlSetTexture(0);
    rlCheckRenderBatchLimit((kAneis * 6 + 3) * kVoltas);
    rlBegin(RL_TRIANGLES);
    const auto miolo = [&] {
        rlColor4ub(cor.r, cor.g, cor.b, cor.a);
        rlVertex3f(pos.x, pos.y, pos.z);
    };
    for (int v = 0; v < kVoltas; ++v) {
        miolo(); vertice(0, v); vertice(0, v + 1);
        for (int n = 0; n < kAneis; ++n) {
            vertice(n, v); vertice(n + 1, v); vertice(n + 1, v + 1);
            vertice(n, v); vertice(n + 1, v + 1); vertice(n, v + 1);
        }
    }
    rlEnd();
}
} // namespace

void TrafficRenderer::pushLights(Environment& env, const Camera3D& cam, const TrafficSystem& traffic) const {
    if (!traffic.defs()) return;
    // Só alguns: o shader tem poucas luzes e os postes e letreiros também contam.
    constexpr size_t kMaxVeiculos = 4;
    constexpr float kAlcanceLuz = 45.0f;
    std::vector<std::pair<float, const Vehicle*>> acesos;
    for (const Vehicle& v : traffic.vehicles()) {
        if (!faroisAcesos(v)) continue;
        const float dx = v.pos.x - cam.position.x, dz = v.pos.z - cam.position.z;
        const float d = v.controle == VehicleControl::Jogador ? -1.0f : std::sqrt(dx * dx + dz * dz);
        if (d < kAlcanceLuz) acesos.push_back({d, &v});
    }
    std::sort(acesos.begin(), acesos.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < std::min(acesos.size(), kMaxVeiculos); ++i) {
        const Vehicle& v = *acesos[i].second;
        const float k = 1.0f - std::clamp((acesos[i].first - 30.0f) / (kAlcanceLuz - 30.0f), 0.0f, 1.0f);
        const Vec3 p = v.pos + directionFromYaw(v.yaw) * (v.meioComprimento + 3.0f);
        env.pushDynamicLight(Vector3{p.x, p.y + 1.1f, p.z}, kFarol, 7.0f, 0.75f * k);
    }
}

float TrafficRenderer::flutua(const Vehicle& v, const VehicleType& t, float tempo) {
    return t.levitacao > 0.0f ? t.levitacao + 0.06f * std::sin(tempo * 2.2f + static_cast<float>(v.id)) : 0.0f;
}

void TrafficRenderer::update(float dt, const TrafficSystem& traffic) {
    if (!traffic.defs()) return;
    for (const Vehicle& v : traffic.vehicles()) {
        const VehicleType& t = traffic.type(v);
        if (!t.rastro) continue;
        Rastro& r = rastros_[v.id];
        r.acumulado += dt;
        if (r.acumulado < 0.04f) continue;
        r.acumulado = 0.0f;
        const Vec3 f = directionFromYaw(v.yaw);
        const Vec3 p = v.pos - f * (v.meioComprimento * 0.95f);
        r.pontos.push_back(Vector3{p.x, p.y + 0.55f + t.levitacao, p.z});
        if (r.pontos.size() > kPontosRastro) r.pontos.erase(r.pontos.begin());
    }
}

void TrafficRenderer::draw(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city, Environment& env,
                           float tempo) const {
    if (!traffic.defs()) return;
    std::vector<const Vehicle*> perto;
    for (const Vehicle& v : traffic.vehicles()) {
        const float dx = v.pos.x - cam.position.x, dz = v.pos.z - cam.position.z;
        if (dx * dx + dz * dz < kDistMax * kDistMax) perto.push_back(&v);
    }
    // Modelos (iluminados pela cena).
    for (const Vehicle* v : perto) {
        const VehicleType& t = traffic.type(*v);
        const bool noChao = t.levitacao <= 0.0f;  // [#167] quem flutua não rola as rodas
        city.drawModel(t.modelo, Vector3{v->pos.x, v->pos.y + flutua(*v, t, tempo), v->pos.z}, v->yaw, env,
                       t.levitacao > 0.0f ? 0.05f : 0.0f, temMotorista(*v, t),
                       noChao ? v->giroRodas : 0.0f, noChao ? v->esterco : 0.0f);
        if (temMotorista(*v, t) && !t.piloto.aroNoModelo && t.piloto.volante > 0.0f) {
            desenharInterior(city, env, t, Vector3{v->pos.x, v->pos.y + flutua(*v, t, tempo), v->pos.z}, v->yaw);
        }
    }
    // Brilhos (aditivos, sem escrever profundidade).
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlDisableBackfaceCulling();  // [farol] facho e cone são folhas vistas dos dois lados
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Vehicle* v : perto) {
        const VehicleType& t = traffic.type(*v);
        const float h = flutua(*v, t, tempo);
        const Vec3 f = directionFromYaw(v->yaw);
        const Vector3 base{v->pos.x, v->pos.y + h, v->pos.z};
        // Some aos poucos com a distância, para não acender de repente.
        const float dist = std::hypot(v->pos.x - cam.position.x, v->pos.z - cam.position.z);
        const float longe = 1.0f - std::clamp((dist - 90.0f) / (kDistMax - 90.0f), 0.0f, 1.0f);
        desenharNeon(Vector3{v->pos.x, v->pos.y + 0.03f, v->pos.z}, v->yaw, v->meiaLargura, v->meioComprimento,
                     0.55f + h * 0.6f, cor(t.neon, (t.levitacao > 0.0f ? 0.6f : 0.5f) * longe));
        // [farol] As lentes e lanternas são as do próprio modelo.
        const CityRenderer::VehicleLamps& luz = city.vehicleLamps(t.modelo, env);
        const bool acesos = faroisAcesos(*v);
        const Rgb vermelho{255, 28, 36};
        desenharLente(luz.lanternas, base, v->yaw, false,
                      cor(vermelho, (v->freando && acesos ? 1.0f : (acesos ? 0.6f : 0.25f)) * longe));
        if (acesos) {
            desenharHalos(luz.lanternas, city.haloTexture(), cam, base, v->yaw, false, v->freando ? 0.55f : 0.38f,
                          cor(vermelho, (v->freando ? 0.85f : 0.45f) * longe));
            desenharFachoNoChao(*v, t, 0.62f * longe);
            const Rgb claro{kFarol.r, kFarol.g, kFarol.b};
            desenharLente(luz.farois, base, v->yaw, true, cor(claro, longe));
            desenharHalos(luz.farois, city.haloTexture(), cam, base, v->yaw, true, 0.6f, cor(claro, 0.8f * longe));
            for (const Vector3& c : luz.farois.centros) {
                const Vector3 p = noMundo(c, base, v->yaw);
                desenharCone(Vec3{p.x, p.y, p.z}, f, cam, city.beamTexture(), v->pos.y + 0.04f, 0.22f * longe);
            }
        }
        // Núcleo rúnico: anéis girando sob o veículo.
        if (t.runico) {
            const Vector3 c{v->pos.x, v->pos.y + h * 0.4f + 0.05f, v->pos.z};
            const float puls = 0.5f + 0.3f * std::sin(tempo * 4.0f + static_cast<float>(v->id));
            DrawCircle3D(c, v->meiaLargura * 1.1f, Vector3{1, 0, 0}, 90.0f, cor(t.neon, puls));
            DrawCircle3D(c, v->meiaLargura * 0.75f, Vector3{1, 0, 0}, 90.0f, cor(t.neon, puls * 0.8f));
            for (int k = 0; k < 6; ++k) {  // traços de runa no anel
                const float a = tempo * 1.5f + static_cast<float>(k) * PI / 3.0f;
                const float r0 = v->meiaLargura * 0.75f, r1 = v->meiaLargura * 1.1f;
                DrawLine3D(Vector3{c.x + std::sin(a) * r0, c.y, c.z + std::cos(a) * r0},
                           Vector3{c.x + std::sin(a + 0.25f) * r1, c.y, c.z + std::cos(a + 0.25f) * r1}, cor(t.neon, puls));
            }
        }
        // Rastro de luz.
        if (t.rastro) {
            const auto it = rastros_.find(v->id);
            if (it != rastros_.end() && v->vel > 1.0f) {
                const auto& pts = it->second.pontos;
                for (size_t k = 1; k < pts.size(); ++k) {
                    const float a = static_cast<float>(k) / static_cast<float>(pts.size());
                    DrawLine3D(pts[k - 1], pts[k], cor(t.neon, a * 0.9f));
                    const Vector3 b0{pts[k - 1].x, pts[k - 1].y - 0.12f, pts[k - 1].z};
                    const Vector3 b1{pts[k].x, pts[k].y - 0.12f, pts[k].z};
                    DrawLine3D(b0, b1, cor(t.neon, a * 0.5f));
                }
            }
        }
    }
    EndBlendMode();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
}

void TrafficRenderer::drawWheel(Vector3 pos, float yaw, const VehicleSeat& lugar) {
    constexpr int kGomos = 20;
    constexpr float kInclina = 25.0f * DEG2RAD;  // o topo do aro se afasta do motorista
    const float s = std::sin(yaw), c = std::cos(yaw);
    auto mundo = [&](float x, float y, float z) {
        return Vector3{pos.x + x * c + z * s, pos.y + y, pos.z - x * s + z * c};
    };
    const float cx = lugar.assento.x, cy = lugar.mao.y, cz = lugar.mao.z, raio = lugar.volante;
    auto aro = [&](float a) {
        const float sobe = std::sin(a) * raio;
        return mundo(cx + std::cos(a) * raio, cy + sobe * std::cos(kInclina), cz + sobe * std::sin(kInclina));
    };
    const Color borracha{150, 155, 170, 255}, metal{95, 100, 112, 255};
    for (int k = 0; k < kGomos; ++k) {
        const float a0 = 2.0f * PI * static_cast<float>(k) / kGomos, a1 = 2.0f * PI * static_cast<float>(k + 1) / kGomos;
        DrawCylinderEx(aro(a0), aro(a1), 0.022f, 0.022f, 8, borracha);
    }
    const Vector3 cubo = mundo(cx, cy, cz);
    for (const float a : {0.0f, PI, 1.5f * PI}) DrawCylinderEx(cubo, aro(a), 0.014f, 0.014f, 6, metal);
    DrawSphere(cubo, 0.045f, metal);
    DrawCylinderEx(cubo, mundo(cx, cy - 0.18f, cz + 0.28f), 0.018f, 0.022f, 8, metal);  // coluna
}

void TrafficRenderer::drawGlass(const Camera3D& cam, const TrafficSystem& traffic, CityRenderer& city,
                                Environment& env, float tempo) const {
    if (!traffic.defs()) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ALPHA);
    for (const Vehicle& v : traffic.vehicles()) {
        const float dx = v.pos.x - cam.position.x, dz = v.pos.z - cam.position.z;
        const VehicleType& t = traffic.type(v);
        if (dx * dx + dz * dz >= kDistMax * kDistMax || !temMotorista(v, t)) continue;
        city.drawGlass(t.modelo, Vector3{v.pos.x, v.pos.y + flutua(v, t, tempo), v.pos.z}, v.yaw, env);
    }
    EndBlendMode();
    rlEnableDepthMask();
}

} // namespace warlock::fe
