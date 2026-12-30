#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "core/Random.hpp"
#include "entity/Entity.hpp"

namespace warlock {

// [chao] Item caído no mundo (saque de mob) esperando ser pego com E.
struct GroundItem {
    uint32_t id = 0;
    std::string item;  // id em itens.json
    int qtd = 1;
    Vec3 pos;
    float idade = 0.0f;  // s desde que caiu
    float duracaoMult = 1.0f;          // [#95] x duração padrão: item raro fica mais tempo
    EntityId dono = kInvalidEntity;    // [#95] quem matou: só ele pega durante a prioridade
    float prioridade = 0.0f;           // [#95] s em que só o dono pega (0 = de todos)
    std::string ponto;                 // [coletaveis] id em coletaveis.json: não some com o tempo (vazio = saque)
};

// Itens no chão: espalha o saque em volta do corpo, some depois de um tempo e
// acha o mais perto do jogador. Lógica pura (o frontend só desenha).
class GroundLoot {
public:
    void clear() { itens_.clear(); }
    void reseed(uint64_t seed) { rng_ = Random(seed); }
    // Solta `qtd` de `item` perto de `centro` (até `espalhar` m). Devolve o id.
    // `duracaoMult`, `dono` e `prioridade` ([#95]): o item fica duracaoMult x a duração padrão e, por
    // `prioridade` s, só `dono` pode pegar (dono inválido = de todos).
    uint32_t drop(const std::string& item, int qtd, const Vec3& centro, float espalhar = 0.8f,
                  float duracaoMult = 1.0f, EntityId dono = kInvalidEntity, float prioridade = 0.0f);
    // [coletaveis] Põe um item escondido exatamente em `pos`, de todos e sem prazo. Devolve o id.
    uint32_t place(const std::string& item, const Vec3& pos, const std::string& ponto);
    // Envelhece os itens; os que passam de `duracao` s somem (0 = nunca). Coletáveis ficam.
    void update(float dt, float duracao);
    // O mais perto de `pos` dentro de `raio` (no plano), ou nullptr.
    // `quem` ([#95]): ignora o que ainda está na prioridade de outro dono (inválido = sem filtro).
    const GroundItem* nearest(const Vec3& pos, float raio, EntityId quem = kInvalidEntity) const;
    // [#95] Todos os itens ao alcance de `quem` em volta de `pos`, do mais perto ao mais longe ("pegar tudo").
    std::vector<uint32_t> allNear(const Vec3& pos, float raio, EntityId quem = kInvalidEntity) const;
    bool canPickUp(const GroundItem& g, EntityId quem) const;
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
