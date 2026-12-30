#pragma once

#include <vector>

#include "city/CityLayout.hpp"
#include "core/Math.hpp"

namespace warlock {

// [rota] Caminho a pé até um ponto do mapa (#190): grade sobre o CityLayout,
// com os obstáculos bloqueados e o meio das ruas mais barato que o resto, e A*.
// Só vira em ângulo reto. Onde não há ruas (Eldoria), desvia de tudo do mesmo jeito.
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

    std::vector<float> custo_;  // custo por metro; 0 = bloqueado
    float celula_ = 2.0f;
    float x0_ = 0.0f, z0_ = 0.0f;
    int nx_ = 0, nz_ = 0;
};

float routeLength(const std::vector<Vec3>& pontos);

} // namespace warlock
