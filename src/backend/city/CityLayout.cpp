#include "city/CityLayout.hpp"

#include <algorithm>
#include <cmath>

#include "world/World.hpp"

namespace warlock {
namespace {

bool circleTouchesBox(const Vec3& p, float r, const AABB& b) {
    const float cx = clampf(p.x, b.min.x, b.max.x);
    const float cz = clampf(p.z, b.min.z, b.max.z);
    const float dx = p.x - cx;
    const float dz = p.z - cz;
    return dx * dx + dz * dz < r * r;
}

} // namespace

int CityLayout::blockAt(const Vec3& p) const {
    const int nx = config.quarteiroesX;
    const int nz = config.quarteiroesZ;
    if (nx <= 0 || nz <= 0 || quarteiroes.empty()) return -1;
    const float cell = config.tamanhoQuarteirao;
    int ix = static_cast<int>(std::floor((p.x - origem.x) / cell));
    int iz = static_cast<int>(std::floor((p.z - origem.z) / cell));
    ix = std::max(0, std::min(nx - 1, ix));
    iz = std::max(0, std::min(nz - 1, iz));
    const int idx = iz * nx + ix;
    return idx < static_cast<int>(quarteiroes.size()) ? idx : -1;
}

int CityLayout::districtIndexAt(const Vec3& p) const {
    const int b = blockAt(p);
    return b < 0 ? -1 : quarteiroes[static_cast<size_t>(b)].distrito;
}

const District* CityLayout::districtAt(const Vec3& p) const {
    const int d = districtIndexAt(p);
    if (d < 0 || d >= static_cast<int>(distritos.size())) return nullptr;
    return &distritos[static_cast<size_t>(d)];
}

int CityLayout::districtIndex(const std::string& id) const {
    for (size_t i = 0; i < distritos.size(); ++i) {
        if (distritos[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

bool CityLayout::pointNearModel(const std::string& distritoId, const std::string& modelo, int indice,
                                float distMin, float distMax, Random& rng, Vec3& out) const {
    const int d = districtIndex(distritoId);
    std::vector<const Placement*> alvos;
    for (const Placement& inst : instancias) {
        if (inst.modelo == modelo && (d < 0 || inst.distrito == d)) alvos.push_back(&inst);
    }
    if (alvos.empty()) return false;
    const int n = static_cast<int>(alvos.size());
    const Placement& alvo = *alvos[static_cast<size_t>(((indice % n) + n) % n)];
    const AABB caixa = alvo.colide ? alvo.colisao : alvo.caixa;
    const Vec3 c = caixa.center();
    const float mx = std::max(0.01f, (caixa.max.x - caixa.min.x) * 0.5f);
    const float mz = std::max(0.01f, (caixa.max.z - caixa.min.z) * 0.5f);
    for (int tentativa = 0; tentativa < 96; ++tentativa) {
        const float ang = rng.range(0.0f, 2.0f * kPi);
        const float dx = std::cos(ang);
        const float dz = std::sin(ang);
        // Distância do centro até a borda da caixa nessa direção.
        const float tx = std::abs(dx) > 1e-4f ? mx / std::abs(dx) : 1e9f;
        const float tz = std::abs(dz) > 1e-4f ? mz / std::abs(dz) : 1e9f;
        const float borda = std::min(tx, tz);
        const float r = borda + rng.range(distMin, std::max(distMin, distMax));
        const Vec3 p{c.x + dx * r, 0.0f, c.z + dz * r};
        if (d >= 0 && districtIndexAt(p) != d) continue;  // a estrutura pode estar na borda da região
        if (isFree(p, 0.8f)) {
            out = p;
            return true;
        }
    }
    return false;
}

bool CityLayout::isFree(const Vec3& p, float raio) const {
    if (p.x - raio < limites.min.x || p.x + raio > limites.max.x ||
        p.z - raio < limites.min.z || p.z + raio > limites.max.z) {
        return false;
    }
    for (const Placement& inst : instancias) {
        // [#128] quem está em cima do obstáculo não está dentro dele
        if (inst.colide && p.y < inst.colisao.max.y - 0.05f && circleTouchesBox(p, raio, inst.colisao)) return false;
    }
    return true;
}

Vec3 CityLayout::posicaoSegura(const Vec3& p) const {
    const bool valido = std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    if (!valido || !limites.containsXZ(p)) return spawnPoint();
    if (p.y > 3.0f) return p;
    return isFree(p, 0.3f) ? p : spawnPoint();
}

std::vector<AABB> CityLayout::colliders() const {
    std::vector<AABB> out;
    for (const Placement& inst : instancias) {
        if (!inst.colide) continue;
        if (inst.relevo.empty()) out.push_back(inst.colisao);
        else out.insert(out.end(), inst.relevo.begin(), inst.relevo.end());
    }
    return out;
}

void CityLayout::applyTo(World& world) const {
    for (const AABB& box : colliders()) world.addCollider(box);
    // [#59] Calçadas e miolo dos quarteirões ficam na altura do meio-fio.
    for (const Block& b : quarteiroes) {
        const RectXZ& c = b.calcada;
        world.addFloor(AABB{{c.x0, 0.0f, c.z0}, {c.x1, config.alturaCalcada, c.z1}});
    }
    for (const Platform& t : plataformas) {  // [eldoria] terraços
        world.addFloor(AABB{{t.area.x0, 0.0f, t.area.z0}, {t.area.x1, t.altura, t.area.z1}});
    }
    world.setBounds(limites);
}

namespace {

// Ponto na faixa andável da calçada de um quarteirão.
Vec3 sidewalkPoint(const Block& b, int lado, float t, float recuo) {
    const RectXZ& c = b.calcada;
    switch (lado) {
    case 0: return {lerp(c.x0, c.x1, t), 0.0f, c.z1 - recuo};  // norte (+Z)
    case 1: return {lerp(c.x0, c.x1, t), 0.0f, c.z0 + recuo};  // sul (-Z)
    case 2: return {c.x1 - recuo, 0.0f, lerp(c.z0, c.z1, t)};  // leste (+X)
    default: return {c.x0 + recuo, 0.0f, lerp(c.z0, c.z1, t)}; // oeste (-X)
    }
}

} // namespace

Vec3 CityLayout::spawnPoint() const {
    if (temChegada) return chegada;  // [eldoria]
    const int centro = districtIndex("centro_neon");
    const Vec3 meio = (limites.min + limites.max) * 0.5f;
    // Quarteirão do centro mais próximo do meio do mapa.
    int melhor = -1;
    float melhorDist = 1e30f;
    for (size_t i = 0; i < quarteiroes.size(); ++i) {
        const Block& b = quarteiroes[i];
        if (centro >= 0 && b.distrito != centro) continue;
        const float d = distanceXZ(b.calcada.center(), meio);
        if (d < melhorDist) {
            melhorDist = d;
            melhor = static_cast<int>(i);
        }
    }
    if (melhor < 0 && !quarteiroes.empty()) melhor = 0;
    if (melhor < 0) return {};
    const Block& b = quarteiroes[static_cast<size_t>(melhor)];
    const float calcada = config.larguraCalcada;
    for (int tentativa = 0; tentativa < 64; ++tentativa) {
        const int lado = tentativa % 4;
        const float t = 0.5f + 0.06f * static_cast<float>((tentativa / 4) % 8) *
                                   ((tentativa / 4) % 2 == 0 ? 1.0f : -1.0f);
        const Vec3 p = sidewalkPoint(b, lado, t, calcada * 0.55f);
        if (isFree(p, 0.9f)) return p;
    }
    // Fallback: meio da rua ao norte do quarteirão.
    return {b.calcada.center().x, 0.0f, b.calcada.z1 + config.larguraRua * 0.5f};
}

Vec3 CityLayout::randomWalkablePoint(const std::string& distritoId, Random& rng) const {
    const int d = districtIndex(distritoId);
    std::vector<const Block*> candidatos;
    for (const Block& b : quarteiroes) {
        if (d < 0 || b.distrito == d) candidatos.push_back(&b);
    }
    if (candidatos.empty()) return spawnPoint();
    const float calcada = config.larguraCalcada;
    for (int tentativa = 0; tentativa < 256; ++tentativa) {
        const Block& b = *candidatos[static_cast<size_t>(
            rng.rangeInt(0, static_cast<int>(candidatos.size()) - 1))];
        Vec3 p;
        const bool parque = b.distrito >= 0 && b.distrito < static_cast<int>(distritos.size()) &&
                            distritos[static_cast<size_t>(b.distrito)].lotes == LotStyle::Parque;
        if (parque && rng.chance(0.5f)) {
            p = {rng.range(b.interior.x0 + 1.0f, b.interior.x1 - 1.0f), 0.0f,
                 rng.range(b.interior.z0 + 1.0f, b.interior.z1 - 1.0f)};
        } else {
            const float margemCanto = calcada / b.calcada.width();
            p = sidewalkPoint(b, rng.rangeInt(0, 3), rng.range(margemCanto, 1.0f - margemCanto),
                              rng.range(calcada * 0.4f, calcada * 0.8f));
        }
        if (isFree(p, 0.7f)) return p;
    }
    return spawnPoint();
}

} // namespace warlock
