#pragma once

#include <cstdint>
#include <string>

#include "core/Math.hpp"
#include "progression/Progression.hpp"

namespace warlock {

using EntityId = uint32_t;
constexpr EntityId kInvalidEntity = 0;

enum class EntityKind { Player, Npc };

// Intenção de movimento de um frame. O jogador gera isso a partir do teclado
// (no futuro, chega pela rede); a IA dos NPCs gera o mesmo comando.
struct MoveInput {
    Vec3 direcao;        // direção no plano XZ, módulo 0..1
    bool correr = false;
    bool pular = false;  // consumido no próximo passo de simulação
};

struct Stats {
    float vida = 100.0f;
    float vidaMax = 100.0f;
    float energia = 100.0f;
    float energiaMax = 100.0f;
};

struct Entity {
    EntityId id = kInvalidEntity;
    EntityKind kind = EntityKind::Npc;
    std::string nome;
    std::string racaId;
    std::string faccaoId;
    std::string modelo;      // opcional: .glb (relativo a assets/) que substitui o modelo da raça

    // Física (pos = ponto no chão, entre os pés)
    Vec3 pos;
    Vec3 vel;
    float yaw = 0.0f;
    bool noChao = true;
    float raio = 0.35f;
    float altura = 1.8f;
    float escala = 1.0f;     // multiplicador visual (proporção da raça)

    // Movimento
    float velocidade = 4.0f;  // caminhada, m/s
    float multCorrida = 1.8f;
    float forcaPulo = 6.0f;
    MoveInput input;

    // Estado para o frontend animar
    bool correndo = false;
    float velocidadeAtual = 0.0f;  // m/s no plano XZ
    float tempoNoAr = 0.0f;

    Stats stats;
    Progress progresso;  // nível e XP (jogador; mobs usam só o nível)
};

} // namespace warlock
