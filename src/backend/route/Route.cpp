#include "route/Route.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>

namespace warlock {
namespace {

constexpr float kCustoRua = 1.0f;
constexpr float kCustoForaDaRua = 2.2f;
constexpr float kAlturaLivre = 2.0f;  // o que começa acima disto passa por cima da cabeça
constexpr float kDiagonal = 1.41421356f;

} // namespace

void RouteGrid::build(const CityLayout& layout, float celula, float folga) {
    celula_ = celula;
    const AABB& lim = layout.limites;
    x0_ = lim.min.x;
    z0_ = lim.min.z;
    nx_ = std::max(1, static_cast<int>(std::ceil((lim.max.x - lim.min.x) / celula)));
    nz_ = std::max(1, static_cast<int>(std::ceil((lim.max.z - lim.min.z) / celula)));
    custo_.assign(static_cast<size_t>(nx_) * static_cast<size_t>(nz_), layout.ruas.empty() ? kCustoRua : kCustoForaDaRua);

    // Aplica `f` nas células cujo centro está no retângulo.
    auto pintar = [&](float ax, float az, float bx, float bz, float valor) {
        const int i0 = std::max(0, static_cast<int>(std::ceil((ax - x0_) / celula_ - 0.5f)));
        const int i1 = std::min(nx_ - 1, static_cast<int>(std::floor((bx - x0_) / celula_ - 0.5f)));
        const int j0 = std::max(0, static_cast<int>(std::ceil((az - z0_) / celula_ - 0.5f)));
        const int j1 = std::min(nz_ - 1, static_cast<int>(std::floor((bz - z0_) / celula_ - 0.5f)));
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) custo_[static_cast<size_t>(index(i, j))] = valor;
        }
    };
    for (const Street& r : layout.ruas) pintar(r.area.x0, r.area.z0, r.area.x1, r.area.z1, kCustoRua);
    for (const RectXZ& r : layout.cruzamentos) pintar(r.x0, r.z0, r.x1, r.z1, kCustoRua);
    for (const AABB& c : layout.colliders()) {
        if (c.min.y >= kAlturaLivre) continue;
        pintar(c.min.x - folga, c.min.z - folga, c.max.x + folga, c.max.z + folga, 0.0f);
    }
}

Vec3 RouteGrid::center(int i) const {
    return {x0_ + (static_cast<float>(i % nx_) + 0.5f) * celula_, 0.0f, z0_ + (static_cast<float>(i / nx_) + 0.5f) * celula_};
}

bool RouteGrid::blocked(const Vec3& p) const {
    const int x = static_cast<int>(std::floor((p.x - x0_) / celula_));
    const int z = static_cast<int>(std::floor((p.z - z0_) / celula_));
    return !inside(x, z) || custo_[static_cast<size_t>(index(x, z))] <= 0.0f;
}

int RouteGrid::nearestFree(const Vec3& p) const {
    const int cx = std::clamp(static_cast<int>(std::floor((p.x - x0_) / celula_)), 0, nx_ - 1);
    const int cz = std::clamp(static_cast<int>(std::floor((p.z - z0_) / celula_)), 0, nz_ - 1);
    int melhor = -1;
    float melhorD = 0.0f;
    for (int r = 0; r < std::max(nx_, nz_); ++r) {
        // Um anel a mais depois do primeiro achado: o canto de um anel fica mais longe que o lado do seguinte.
        if (melhor >= 0 && static_cast<float>(r - 1) * celula_ > melhorD) break;
        for (int z = cz - r; z <= cz + r; ++z) {
            for (int x = cx - r; x <= cx + r; ++x) {
                if (std::max(std::abs(x - cx), std::abs(z - cz)) != r || !inside(x, z)) continue;
                if (custo_[static_cast<size_t>(index(x, z))] <= 0.0f) continue;
                const Vec3 c = center(index(x, z));
                const float d = std::hypot(c.x - p.x, c.z - p.z);
                if (melhor < 0 || d < melhorD) {
                    melhor = index(x, z);
                    melhorD = d;
                }
            }
        }
    }
    return melhor;
}

float RouteGrid::lineCost(const Vec3& a, const Vec3& b) const {
    const float d = std::hypot(b.x - a.x, b.z - a.z);
    const int n = std::max(1, static_cast<int>(std::ceil(d / (celula_ * 0.1f))));
    float total = 0.0f;
    for (int k = 0; k < n; ++k) {
        const float t = (static_cast<float>(k) + 0.5f) / static_cast<float>(n);
        const int x = static_cast<int>(std::floor((a.x + (b.x - a.x) * t - x0_) / celula_));
        const int z = static_cast<int>(std::floor((a.z + (b.z - a.z) * t - z0_) / celula_));
        if (!inside(x, z) || custo_[static_cast<size_t>(index(x, z))] <= 0.0f) return -1.0f;
        total += custo_[static_cast<size_t>(index(x, z))] * d / static_cast<float>(n);
    }
    return total;
}

std::vector<Vec3> RouteGrid::find(const Vec3& de, const Vec3& ate) const {
    if (custo_.empty()) return {};
    const int inicio = nearestFree(de);
    const int fim = nearestFree(ate);
    if (inicio < 0 || fim < 0) return {};

    const size_t total = custo_.size();
    std::vector<float> g(total, -1.0f);
    std::vector<int> pai(total, -1);
    std::vector<char> fechado(total, 0);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> aberta;
    const int fx = fim % nx_, fz = fim / nx_;
    auto h = [&](int x, int z) {  // distância em 8 direções ao custo mínimo
        const float dx = static_cast<float>(std::abs(x - fx));
        const float dz = static_cast<float>(std::abs(z - fz));
        return (std::max(dx, dz) + (kDiagonal - 1.0f) * std::min(dx, dz)) * celula_ * kCustoRua;
    };
    g[static_cast<size_t>(inicio)] = 0.0f;
    aberta.push({h(inicio % nx_, inicio / nx_), inicio});
    while (!aberta.empty()) {
        const int i = aberta.top().second;
        aberta.pop();
        if (i == fim) break;
        if (fechado[static_cast<size_t>(i)]) continue;
        fechado[static_cast<size_t>(i)] = 1;
        const int x = i % nx_, z = i / nx_;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dz == 0) || !inside(x + dx, z + dz)) continue;
                const int j = index(x + dx, z + dz);
                const float cj = custo_[static_cast<size_t>(j)];
                if (cj <= 0.0f || fechado[static_cast<size_t>(j)]) continue;
                const bool diagonal = dx != 0 && dz != 0;
                // Na diagonal não raspa a quina de um obstáculo.
                if (diagonal && (custo_[static_cast<size_t>(index(x + dx, z))] <= 0.0f ||
                                 custo_[static_cast<size_t>(index(x, z + dz))] <= 0.0f)) continue;
                const float passo = (diagonal ? kDiagonal : 1.0f) * celula_ * (custo_[static_cast<size_t>(i)] + cj) * 0.5f;
                const float novo = g[static_cast<size_t>(i)] + passo;
                if (g[static_cast<size_t>(j)] >= 0.0f && novo >= g[static_cast<size_t>(j)]) continue;
                g[static_cast<size_t>(j)] = novo;
                pai[static_cast<size_t>(j)] = i;
                aberta.push({novo + h(x + dx, z + dz), j});
            }
        }
    }
    if (fim != inicio && pai[static_cast<size_t>(fim)] < 0) return {};

    std::vector<int> celulas;
    for (int i = fim; i >= 0; i = pai[static_cast<size_t>(i)]) celulas.push_back(i);
    std::reverse(celulas.begin(), celulas.end());

    // Endireita: pula pontos enquanto a reta não bate em nada nem sai mais cara que o caminho.
    std::vector<Vec3> out;
    size_t a = 0;
    out.push_back(center(celulas[0]));
    while (a + 1 < celulas.size()) {
        size_t b = a + 1;
        for (size_t k = a + 2; k < celulas.size(); ++k) {
            const float reta = lineCost(center(celulas[a]), center(celulas[k]));
            const float andado = g[static_cast<size_t>(celulas[k])] - g[static_cast<size_t>(celulas[a])];
            if (reta >= 0.0f && reta <= andado + 0.5f) b = k;
        }
        out.push_back(center(celulas[b]));
        a = b;
    }
    // As pontas exatas entram quando estão livres (no lugar do centro da célula, se a reta não raspa nada).
    auto ponta = [&](const Vec3& p, bool inicioDoCaminho) {
        if (blocked(p)) return;
        const Vec3 q{p.x, 0.0f, p.z};
        const bool troca = out.size() > 1 && lineCost(q, inicioDoCaminho ? out[1] : out[out.size() - 2]) >= 0.0f;
        if (troca) (inicioDoCaminho ? out.front() : out.back()) = q;
        else out.insert(inicioDoCaminho ? out.begin() : out.end(), q);
    };
    ponta(de, true);
    ponta(ate, false);
    if (out.size() == 1) out.push_back(out.front());
    return out;
}

float routeLength(const std::vector<Vec3>& pontos) {
    float total = 0.0f;
    for (size_t i = 1; i < pontos.size(); ++i) total += std::hypot(pontos[i].x - pontos[i - 1].x, pontos[i].z - pontos[i - 1].z);
    return total;
}

} // namespace warlock
