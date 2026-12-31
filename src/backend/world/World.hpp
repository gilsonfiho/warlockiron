#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "core/Random.hpp"
#include "entity/Entity.hpp"
#include "world/GameData.hpp"

namespace warlock {

struct PhysicsConfig {
    float gravidade = -22.0f;           // pulo humano ~0.85 m, ~0.55 s no ar
    float aceleracaoChao = 24.0f;       // ~0.2 s para atingir a velocidade de caminhada
    float desaceleracaoChao = 32.0f;    // para um pouco mais rápido do que arranca
    float aceleracaoAr = 7.0f;          // pouco controle no ar
    float velocidadeGiro = 10.0f;       // rad/s (meia volta em ~0.3 s)
    float custoEnergiaCorrida = 12.0f;  // por segundo
    float regenEnergia = 8.0f;          // por segundo
    float energiaMinimaCorrida = 5.0f;
    float fatorAgachado = 0.5f;         // [#168] fração da velocidade de caminhada
};

// [#128] Topo de um obstáculo móvel (veículo): caixa orientada onde dá para ficar em pé.
struct Apoio {
    Vec3 centro;
    float yaw = 0.0f;
    float meiaLargura = 1.0f;
    float meioComprimento = 1.0f;
    float topo = 0.0f;
};

// Estado da simulação. Não conhece raylib: recebe comandos (MoveInput) e
// avança com passo fixo. É a parte que vira servidor no multiplayer.
class World {
public:
    explicit World(uint64_t seed = 1337);

    void setData(const GameData* data) { data_ = data; }
    const GameData* data() const { return data_; }

    uint64_t seed() const { return seed_; }
    Random& rng() { return rng_; }
    double tempo() const { return tempo_; }

    // Entidades -----------------------------------------------------------
    EntityId spawn(Entity e);
    // Cria um personagem a partir da raça (ficha, tamanho e facção padrão). [classes] O jogador
    // recebe classeId; vazia ou de outra raça, fica a classe padrão e classeEscolhida = false.
    EntityId spawnCharacter(const std::string& nome, const std::string& racaId,
                            EntityKind kind, const Vec3& pos, float yaw = 0.0f,
                            const std::string& faccaoId = "", const std::string& classeId = "");
    bool remove(EntityId id);
    Entity* get(EntityId id);
    const Entity* get(EntityId id) const;
    std::vector<Entity>& entities() { return entities_; }
    const std::vector<Entity>& entities() const { return entities_; }

    EntityId playerId() const { return playerId_; }
    void setPlayerId(EntityId id) { playerId_ = id; }
    Entity* player() { return get(playerId_); }
    const Entity* player() const { return get(playerId_); }

    // Colisão -------------------------------------------------------------
    void addCollider(const AABB& box) { colliders_.push_back(box); }
    void clearColliders() { colliders_.clear(); }
    const std::vector<AABB>& colliders() const { return colliders_; }
    void setBounds(const AABB& b) { bounds_ = b; hasBounds_ = true; }
    // Pisos elevados (calçadas): área XZ com a altura do piso em max.y.
    void addFloor(const AABB& area) { pisos_.push_back(area); }
    const std::vector<AABB>& floors() const { return pisos_; }
    // Altura do chão em (x, z): o piso mais alto que contém o ponto, ou 0.
    float groundHeight(const Vec3& p) const;
    // [#128] Topos de veículos, refeitos a cada passo pelo tráfego.
    std::vector<Apoio>& supports() { return apoios_; }
    // Onde os pés apoiam em (x, z): piso, topo de obstáculo ou de veículo que não
    // esteja acima de 'pe' (altura dos pés antes do passo).
    float supportHeight(const Vec3& p, float raio, float pe) const;
    const AABB& bounds() const { return bounds_; }
    // [interiores] Salas fora dos limites do mapa: quem está numa delas fica preso a ela, não ao mapa.
    void addRoom(const AABB& sala) { salas_.push_back(sala); }
    const std::vector<AABB>& rooms() const { return salas_; }

    // Primeiro contato do segmento com algum collider (t em [0,1]) ou > 1.
    float raycast(const Vec3& from, const Vec3& to) const;

    // Simulação -----------------------------------------------------------
    void setInput(EntityId id, const MoveInput& input);
    void update(float dt);

    PhysicsConfig& physics() { return physics_; }

    // Limpa entidades e colliders (troca de mapa ou carregar save).
    void reset(uint64_t seed);

private:
    void stepEntity(Entity& e, float dt);
    void stepMounted(Entity& e, const MountDef& m, float dt);  // [montarias]
    void resolveCollisions(Entity& e);
    bool solidFor(const Entity& jogador, const Entity& npc) const;  // [#127] mob ou NPC hostil vivo
    void separatePlayersFromMobs(float dt);
    // Apoia a entidade no chão ou em cima de um obstáculo; yAntes = pés antes do passo.
    void landOnGround(Entity& e, float dt, float yAntes);
    // [#128] No ar, andando contra uma borda pouco acima dos pés, o jogador sobe nela.
    void climbLedge(Entity& e, const Vec3& dir) const;

    const GameData* data_ = nullptr;
    uint64_t seed_;
    Random rng_;
    double tempo_ = 0.0;
    EntityId nextId_ = 1;
    EntityId playerId_ = kInvalidEntity;
    std::vector<Entity> entities_;
    std::vector<Vec3> anteriores_;  // posições no início do passo, na ordem de entities_
    std::vector<AABB> colliders_;
    std::vector<AABB> pisos_;
    std::vector<Apoio> apoios_;
    std::vector<AABB> salas_;
    AABB bounds_{};
    bool hasBounds_ = false;
    PhysicsConfig physics_;
};

} // namespace warlock
