#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "core/Random.hpp"

namespace warlock {

// [chao] Item caído no mundo (saque de mob) esperando ser pego com E.
struct GroundItem {
    uint32_t id = 0;
    std::string item;  // id em itens.json
    int qtd = 1;
    Vec3 pos;
    float idade = 0.0f;  // s desde que caiu
};

// Itens no chão: espalha o saque em volta do corpo, some depois de um tempo e
// acha o mais perto do jogador. Lógica pura (o frontend só desenha).
class GroundLoot {
public:
    void clear() { itens_.clear(); }
    void reseed(uint64_t seed) { rng_ = Random(seed); }
    // Solta `qtd` de `item` perto de `centro` (até `espalhar` m). Devolve o id.
    uint32_t drop(const std::string& item, int qtd, const Vec3& centro, float espalhar = 0.8f);
    // Envelhece os itens; os que passam de `duracao` s somem (0 = nunca).
    void update(float dt, float duracao);
    // O mais perto de `pos` dentro de `raio` (no plano), ou nullptr.
    const GroundItem* nearest(const Vec3& pos, float raio) const;
    const GroundItem* find(uint32_t id) const;
    // Tira `qtd` do item (todo, se qtd >= o que há). false se não existir.
    bool take(uint32_t id, int qtd);
    const std::vector<GroundItem>& all() const { return itens_; }

private:
    std::vector<GroundItem> itens_;
    uint32_t proximo_ = 1;
    Random rng_{0x4C4F4F54u};
};

} // namespace warlock
