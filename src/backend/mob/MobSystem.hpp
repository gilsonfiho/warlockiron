#pragma once

#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "mob/Mob.hpp"
#include "npc/NpcSystem.hpp"
#include "world/World.hpp"

namespace warlock {

// Recompensa de um mob derrotado: XP (já ajustado pela diferença de nível com
// quem matou) e o saque sorteado. O Game soma o XP na progressão e põe os
// itens no inventário.
struct MobReward {
    std::string mob;
    std::string nome;
    int nivel = 1;
    EntityId matador = kInvalidEntity;
    int xp = 0;
    std::vector<DropRoll> itens;
    bool chefe = false;  // [#95]
    Vec3 pos;
};

// Um mob vivo (ou caído) no mundo.
struct MobInstance {
    EntityId entity = kInvalidEntity;
    std::string mob;
    int area = -1;  // índice em MobDatabase::areas(), -1 = avulso
};

// Spawn por área com limite, respawn com tempo e distância mínima do jogador.
// A IA é a dos NPCs hostis (NpcSystem): patrulha ou vaga, percebe, persegue,
// ataca e volta. Não conhece raylib nem a cidade: os pontos vêm de
// `escolherPonto` (CityLayout::randomWalkablePoint no jogo).
class MobSystem {
public:
    explicit MobSystem(uint64_t seed = 0x4D0B5u) : rng_(seed) {}

    void setData(const MobDatabase* mobs, const DropDatabase* drops) {
        mobs_ = mobs;
        drops_ = drops;
    }
    // [#95] Contador de pity do jogador (abates sem raro); o Game guarda no save.
    void setPity(DropPity* pity) { pity_ = pity; }
    void setPointFn(DistrictPointFn fn) { escolherPonto_ = std::move(fn); }
    // [eldoria] Mundo atual: só as áreas desse mundo (campo "mundo" em
    // mobs.json > areas, padrão "nexo") ganham mobs.
    void setRealm(const std::string& mundo) { mundo_ = mundo; }
    const std::string& realm() const { return mundo_; }
    void reseed(uint64_t seed) { rng_.reseed(seed); }
    // Área segura (ponto de partida e renascimento): mob nunca nasce perto dela.
    void setSafePoint(const Vec3& p) {
        seguro_ = p;
        temSeguro_ = true;
    }

    // Esquece tudo (as entidades somem junto com o World::reset).
    void clear();

    // Enche todas as áreas até o limite.
    void populate(World& world, NpcSystem& npcs);

    // Cria um mob em `pos` (fora de área, para testes e eventos).
    EntityId spawnMob(World& world, NpcSystem& npcs, const MobDef& def, const Vec3& pos, int area = -1);

    // Tira o mob do mundo agora, sem recompensa nem respawn ([fauna]: bicho que dorme ou foi domado).
    bool despawn(World& world, NpcSystem& npcs, EntityId id);

    // Corpos somem após tempo_corpo; vagas reabrem após o respawn da área.
    // Chamar no passo fixo, depois do CombatSystem::update.
    void update(World& world, NpcSystem& npcs, float dt);

    // Morte vinda do CombatSystem (onKill ou eventos). Se for mob, calcula o XP
    // e sorteia o saque. Retorna true se era um mob.
    bool onDeath(World& world, const CombatEvent& ev);

    std::vector<MobReward> takeRewards();
    std::vector<EntityId> takeRemoved();  // entidades removidas (frontend esquece a animação)

    const std::vector<MobInstance>& instances() const { return mobsVivos_; }
    const MobInstance* find(EntityId id) const;
    int countInArea(int area) const;   // vivos + caídos
    int pendingInArea(int area) const; // vagas esperando o respawn

private:
    bool trySpawnInArea(World& world, NpcSystem& npcs, int area);
    const MobDef* pickMob(const MobArea& a);

    struct Pendente {
        int area = -1;
        float tempo = 0.0f;
    };

    const MobDatabase* mobs_ = nullptr;
    const DropDatabase* drops_ = nullptr;
    DropPity* pity_ = nullptr;
    DistrictPointFn escolherPonto_;
    std::string mundo_ = "nexo";
    Vec3 seguro_;
    bool temSeguro_ = false;
    Random rng_;
    std::vector<MobInstance> mobsVivos_;
    std::vector<Pendente> pendentes_;
    std::vector<MobReward> recompensas_;
    std::vector<EntityId> removidos_;
};

} // namespace warlock
