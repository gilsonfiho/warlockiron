#pragma once

#include <vector>

#include "city/CityLayout.hpp"
#include "core/Math.hpp"

namespace warlock {

// [rota] Caminho a pé até um ponto do mapa (#190): grade sobre o CityLayout,
// com os obstáculos bloqueados e as ruas mais baratas que o resto, e A*.
// Onde não há ruas (Eldoria), vale o caminho mais curto desviando de tudo.
class RouteGrid {
public:
    void build(const CityLayout& layout, float celula = 2.0f, float folga = 0.6f);
    void clear() { custo_.clear(); }
    bool empty() const { return custo_.empty(); }

    // Pontos de `de` até `ate` (y = 0). Ponta dentro de um obstáculo vai para o
    // ponto livre mais perto. Vazio se não há caminho.
    std::vector<Vec3> find(const Vec3& de, const Vec3& ate) const;

    bool blocked(const Vec3& p) const;

private:
    int index(int x, int z) const { return z * nx_ + x; }
    bool inside(int x, int z) const { return x >= 0 && z >= 0 && x < nx_ && z < nz_; }
    Vec3 center(int i) const;
    int nearestFree(const Vec3& p) const;
    float lineCost(const Vec3& a, const Vec3& b) const;  // < 0: bate em obstáculo

    std::vector<float> custo_;  // custo por metro; 0 = bloqueado
    float celula_ = 2.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int nx_ = 0, nz_ = 0;
};

float routeLength(const std::vector<Vec3>& pontos);

} // namespace warlock
