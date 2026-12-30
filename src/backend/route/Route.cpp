#include "route/Route.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>

namespace warlock {
namespace {

constexpr float kCustoEixo = 1.0f;       // meio da rua
constexpr float kCustoRua = 1.6f;        // resto do asfalto
constexpr float kCustoForaDaRua = 3.5f;
constexpr float kAlturaLivre = 2.0f;  // o que começa acima disto passa por cima da cabeça
constexpr float kCustoCurva = 14.0f;     // cada curva "custa" isto em metros: poucas e bem marcadas
constexpr int kDx[4] = {1, 0, -1, 0};
constexpr int kDz[4] = {0, 1, 0, -1};

} // namespace

void RouteGrid::build(const CityLayout& layout, float celula, float folga) {
    celula_ = celula;
    const AABB& lim = layout.limites;
    x0_ = lim.min.x;
    z0_ = lim.min.z;
    nx_ = std::max(1, static_cast<int>(std::ceil((lim.max.x - lim.min.x) / celula)));
    nz_ = std::max(1, static_cast<int>(std::ceil((lim.max.z - lim.min.z) / celula)));
    custo_.assign(static_cast<size_t>(nx_) * static_cast<size_t>(nz_), layout.ruas.empty() ? kCustoEixo : kCustoForaDaRua);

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
    // O eixo de cada rua (atravessando os cruzamentos) é o caminho preferido.
    for (const Street& r : layout.ruas) {
        const Vec3 m = r.area.center();
        const float meia = (r.aoLongoDeX ? r.area.depth() : r.area.width()) * 0.5f;
        if (r.aoLongoDeX) pintar(r.area.x0 - meia, m.z - celula * 0.5f, r.area.x1 + meia, m.z + celula * 0.5f, kCustoEixo);
        else pintar(m.x - celula * 0.5f, r.area.z0 - meia, m.x + celula * 0.5f, r.area.z1 + meia, kCustoEixo);
    }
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

std::vector<Vec3> RouteGrid::find(const Vec3& de, const Vec3& ate) const {
    if (custo_.empty()) return {};
    const int inicio = nearestFree(de);
    const int fim = nearestFree(ate);
    if (inicio < 0 || fim < 0) return {};

    // A* em 4 direções. O estado é (célula, direção de chegada), para cobrar as curvas.
    const size_t total = custo_.size() * 4;
    std::vector<float> g(total, -1.0f);
    std::vector<int> pai(total, -1);
    std::vector<char> fechado(total, 0);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> aberta;
    const int fx = fim % nx_, fz = fim / nx_;
    auto h = [&](int x, int z) { return static_cast<float>(std::abs(x - fx) + std::abs(z - fz)) * celula_ * kCustoEixo; };
    for (int d = 0; d < 4; ++d) {
        g[static_cast<size_t>(inicio * 4 + d)] = 0.0f;
        aberta.push({h(inicio % nx_, inicio / nx_), inicio * 4 + d});
    }
    int chegada = -1;
    while (!aberta.empty()) {
        const int e = aberta.top().second;
        aberta.pop();
        const int i = e / 4, dir = e % 4;
        if (i == fim) {
            chegada = e;
            break;
        }
        if (fechado[static_cast<size_t>(e)]) continue;
        fechado[static_cast<size_t>(e)] = 1;
        const int x = i % nx_, z = i / nx_;
        for (int d = 0; d < 4; ++d) {
            if (d == (dir + 2) % 4 || !inside(x + kDx[d], z + kDz[d])) continue;  // sem meia-volta
            const int j = index(x + kDx[d], z + kDz[d]);
            const float cj = custo_[static_cast<size_t>(j)];
            const int ej = j * 4 + d;
            if (cj <= 0.0f || fechado[static_cast<size_t>(ej)]) continue;
            const float passo = celula_ * (custo_[static_cast<size_t>(i)] + cj) * 0.5f + (d != dir ? kCustoCurva : 0.0f);
            const float novo = g[static_cast<size_t>(e)] + passo;
            if (g[static_cast<size_t>(ej)] >= 0.0f && novo >= g[static_cast<size_t>(ej)]) continue;
            g[static_cast<size_t>(ej)] = novo;
            pai[static_cast<size_t>(ej)] = e;
            aberta.push({novo + h(x + kDx[d], z + kDz[d]), ej});
        }
    }
    if (chegada < 0) return {};

    std::vector<int> estados;
    for (int e = chegada; e >= 0; e = pai[static_cast<size_t>(e)]) estados.push_back(e);
    std::reverse(estados.begin(), estados.end());

    // Só as pontas e as quinas. O estado inicial não andou: a direção dele não conta.
    std::vector<Vec3> out{center(inicio)};
    for (size_t k = 1; k + 1 < estados.size(); ++k) {
        if (estados[k + 1] % 4 != estados[k] % 4) out.push_back(center(estados[k] / 4));
    }
    if (estados.size() > 1) out.push_back(center(fim));

    // Liga as pontas exatas (quando livres) sem quebrar os ângulos retos: o trecho da ponta
    // inteiro desliza, dentro da fileira de células dele, até ficar em frente ao ponto.
    const bool temDe = !blocked(de), temAte = !blocked(ate);
    const Vec3 a{de.x, 0.0f, de.z}, b{ate.x, 0.0f, ate.z};
    if (out.size() == 1) {
        const Vec3 p = temDe ? a : out[0];
        const Vec3 q = temAte ? b : out[0];
        return {p, Vec3{q.x, 0.0f, p.z}, q};
    }
    auto aoLongoDeX = [](const Vec3& p, const Vec3& q) { return std::abs(q.z - p.z) < 1e-3f; };
    auto deslizar = [&](const Vec3& p, Vec3& ponta, Vec3& vizinho) {
        if (aoLongoDeX(ponta, vizinho)) ponta.z = vizinho.z = p.z;
        else ponta.x = vizinho.x = p.x;
        if (aoLongoDeX(ponta, vizinho)) ponta.x = p.x;
        else ponta.z = p.z;
    };
    if (temDe) deslizar(a, out.front(), out[1]);
    if (temAte) {
        if (temDe && out.size() == 2) {  // um trecho só, já preso no começo: fecha em L
            out.back() = aoLongoDeX(out[0], out[1]) ? Vec3{b.x, 0.0f, a.z} : Vec3{a.x, 0.0f, b.z};
            out.push_back(b);
        } else {
            deslizar(b, out.back(), out[out.size() - 2]);
        }
    }
    return out;
}

float routeLength(const std::vector<Vec3>& pontos) {
    float total = 0.0f;
    for (size_t i = 1; i < pontos.size(); ++i) total += std::hypot(pontos[i].x - pontos[i - 1].x, pontos[i].z - pontos[i - 1].z);
    return total;
}

} // namespace warlock
