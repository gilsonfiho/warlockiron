#include "item/GroundLoot.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace warlock {

uint32_t GroundLoot::drop(const std::string& item, int qtd, const Vec3& centro, float espalhar, float duracaoMult,
                          EntityId dono, float prioridade) {
    GroundItem g;
    g.duracaoMult = std::max(0.1f, duracaoMult);
    g.dono = dono;
    g.prioridade = std::max(0.0f, prioridade);
    g.id = proximo_++;
    g.item = item;
    g.qtd = std::max(1, qtd);
    const float ang = rng_.range(0.0f, 2.0f * kPi);
    const float r = espalhar * std::sqrt(rng_.nextFloat());
    g.pos = Vec3{centro.x + std::cos(ang) * r, centro.y, centro.z + std::sin(ang) * r};
    itens_.push_back(g);
    return g.id;
}

uint32_t GroundLoot::place(const std::string& item, const Vec3& pos, const std::string& ponto) {
    GroundItem g;
    g.id = proximo_++;
    g.item = item;
    g.pos = pos;
    g.ponto = ponto;
    itens_.push_back(g);
    return g.id;
}

void GroundLoot::update(float dt, float duracao) {
    for (GroundItem& g : itens_) g.idade += dt;
    if (duracao <= 0.0f) return;
    itens_.erase(std::remove_if(itens_.begin(), itens_.end(),
                                [&](const GroundItem& g) { return g.ponto.empty() && g.idade >= duracao * g.duracaoMult; }),
                 itens_.end());
}

bool GroundLoot::canPickUp(const GroundItem& g, EntityId quem) const {
    if (quem == kInvalidEntity || g.dono == kInvalidEntity || g.dono == quem) return true;
    return g.idade >= g.prioridade;
}

const GroundItem* GroundLoot::nearest(const Vec3& pos, float raio, EntityId quem) const {
    const GroundItem* melhor = nullptr;
    float melhorD = raio;
    for (const GroundItem& g : itens_) {
        if (std::fabs(g.pos.y - pos.y) > 1.5f) continue;
        if (!canPickUp(g, quem)) continue;
        const float d = distanceXZ(g.pos, pos);
        if (d <= melhorD) {
            melhor = &g;
            melhorD = d;
        }
    }
    return melhor;
}

std::vector<uint32_t> GroundLoot::allNear(const Vec3& pos, float raio, EntityId quem) const {
    std::vector<std::pair<float, uint32_t>> v;
    for (const GroundItem& g : itens_) {
        if (std::fabs(g.pos.y - pos.y) > 1.5f || !canPickUp(g, quem)) continue;
        const float d = distanceXZ(g.pos, pos);
        if (d <= raio) v.emplace_back(d, g.id);
    }
    std::sort(v.begin(), v.end());
    std::vector<uint32_t> out;
    for (const auto& p : v) out.push_back(p.second);
    return out;
}

const GroundItem* GroundLoot::find(uint32_t id) const {
    for (const GroundItem& g : itens_) {
        if (g.id == id) return &g;
    }
    return nullptr;
}

bool GroundLoot::take(uint32_t id, int qtd) {
    auto it = std::find_if(itens_.begin(), itens_.end(), [&](const GroundItem& g) { return g.id == id; });
    if (it == itens_.end()) return false;
    it->qtd -= std::max(0, qtd);
    if (it->qtd <= 0) itens_.erase(it);
    return true;
}

} // namespace warlock
