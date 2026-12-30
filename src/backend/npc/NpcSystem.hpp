#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "core/Random.hpp"
#include "npc/Npc.hpp"
#include "world/World.hpp"

namespace warlock {

struct NpcAiConfig {
    float raioChegada = 0.45f;     // m: considera o ponto alcançado
    float giroOlhar = 5.0f;        // rad/s ao virar para o jogador
    float giroDescanso = 2.0f;     // rad/s ao voltar à direção de descanso
    float velocidadePreso = 0.25f; // m/s: abaixo disso, querendo andar, conta como preso
    float tempoPresoMax = 1.5f;    // s preso antes de desistir do ponto
    float falaDuracao = 4.0f;      // s que o balão fica na tela
    float falaRecarga = 25.0f;     // s até repetir a fala para o mesmo jogador
};

// IA dos NPCs. A cada passo fixo gera um MoveInput por NPC e entrega ao
// World pelo mesmo caminho do jogador (World::setInput). Nada de teleporte:
// a física, a colisão e a animação valem igual para todo mundo.
class NpcSystem {
public:
    explicit NpcSystem(uint64_t seed = 0xA11CEu) : rng_(seed) {}

    // Cria a entidade no mundo e registra o NPC com origem em `origem`.
    EntityId spawn(World& world, const NpcDef& def, const Vec3& origem);
    void clear() { npcs_.clear(); }
    void remove(EntityId id);  // [mobs] esquece o NPC (a entidade sai do World por fora)

    // Chamar antes de World::update, no mesmo passo fixo.
    void update(World& world, float dt);

    NpcState* find(EntityId id);
    const NpcState* find(EntityId id) const;
    std::vector<NpcState>& npcs() { return npcs_; }
    const std::vector<NpcState>& npcs() const { return npcs_; }

    // Em diálogo o NPC para e encara o jogador.
    void setInDialogue(EntityId id, bool emDialogo);

    // Diálogo a usar agora (o alternativo hostil, se houver e a atitude pedir).
    static const std::string& dialogueIdFor(const NpcState& s);

    // [combate] Sem sistema de combate os NPCs só passeiam e conversam.
    void setCombat(CombatSystem* combat) { combat_ = combat; }

    NpcAiConfig& config() { return cfg_; }
    void reseed(uint64_t seed) { rng_.reseed(seed); }

private:
    void think(World& world, NpcState& s, Entity& e, const Entity* player, float dt);
    bool moveTo(World& world, NpcState& s, Entity& e, float dt);  // true ao chegar
    Vec3 pickWanderPoint(const World& world, const NpcState& s, const Entity& e);
    void advanceWaypoint(NpcState& s);
    void stop(World& world, NpcState& s);
    bool thinkCombat(World& world, NpcState& s, Entity& e, const Entity* player, float dt);

    std::vector<NpcState> npcs_;
    NpcAiConfig cfg_;
    Random rng_;
    CombatSystem* combat_ = nullptr;
};

// Gira o corpo suavemente até `alvoYaw` com velocidade máxima `giro` (rad/s).
void turnTowards(Entity& e, float alvoYaw, float giro, float dt);

// Posiciona NPCs sem depender de como a cidade é feita: o Game injeta
// `escolherPonto` (na integração final vem de CityLayout::randomWalkablePoint).
using DistrictPointFn = std::function<Vec3(const std::string& distritoId, Random&)>;

// [eldoria] Ponto em volta de uma estrutura do distrito (NpcDef::pertoDe). false = não achou.
using AnchorPointFn = std::function<bool(const NpcDef& def, Random&, Vec3& out)>;

// [interiores] Lugar do NPC dentro de um prédio (NpcDef::interior e ponto); acerta também o yaw.
using InteriorPointFn = std::function<bool(NpcDef& def, Vec3& out)>;

class NpcSpawner {
public:
    // Cria todos os NPCs do banco. NPC com "posicao" usa a posição fixa; os
    // outros pedem um ponto do distrito a `escolherPonto`. Raças
    // desconhecidas são puladas e reportadas em avisos. [eldoria] Só nascem
    // os NPCs do `mundo` atual (campo "mundo" do npcs.json, padrão "nexo").
    static std::vector<EntityId> spawnAll(const NpcDatabase& db, World& world, NpcSystem& npcs,
                                          const DistrictPointFn& escolherPonto, Random& rng,
                                          std::vector<std::string>* avisos = nullptr,
                                          const std::string& mundo = "nexo",
                                          const AnchorPointFn& pertoDeEstrutura = {},
                                          const InteriorPointFn& noInterior = {});
};

} // namespace warlock
