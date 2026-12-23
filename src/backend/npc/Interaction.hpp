#pragma once

#include <set>
#include <string>

#include "dialogue/Dialogue.hpp"
#include "npc/NpcSystem.hpp"

namespace warlock {

// Descobre com qual NPC o jogador pode falar agora ("[E] Falar com <nome>").
class InteractionSystem {
public:
    float alcance = 2.5f;          // m, da borda do NPC até o centro do jogador
    float anguloMaxGraus = 75.0f;  // meia abertura do cone à frente do jogador
    float alcanceSemAngulo = 0.9f; // colado no jogador vale em qualquer direção

    // NPC interagível mais próximo à frente do jogador, ou kInvalidEntity.
    EntityId findTarget(const World& world, const NpcSystem& npcs) const;
};

// Liga a sessão de diálogo ao NPC: começa, escolhe opções e encerra,
// avisando o NpcSystem para o NPC parar e encarar o jogador enquanto isso.
class Conversation {
public:
    // Monta o contexto (raças, facções, atitude) e abre o diálogo do NPC.
    // [missoes] com `missoes`, falar com o NPC avança objetivos de falar/entregar antes do diálogo abrir.
    // `faccoes` e `flags` recebem as ações do diálogo e precisam viver até o fim.
    bool begin(World& world, NpcSystem& npcs, const DialogueRegistry& dialogos, EntityId npc,
               FactionSystem* faccoes, std::set<std::string>* flags, QuestLog* missoes = nullptr,
               Reputation* reputacao = nullptr);
    // Escolhe a i-ésima opção visível; se a conversa acabar, libera o NPC.
    bool choose(size_t i, NpcSystem& npcs);
    void end(NpcSystem& npcs);

    bool active() const { return session_.active(); }
    EntityId npc() const { return npc_; }
    const DialogueSession& session() const { return session_; }
    const std::string& racaNpc() const { return session_.context().racaNpc; }

private:
    DialogueSession session_;
    EntityId npc_ = kInvalidEntity;
};

} // namespace warlock
