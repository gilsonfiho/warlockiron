#include "npc/Interaction.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

EntityId InteractionSystem::findTarget(const World& world, const NpcSystem& npcs) const {
    const Entity* p = world.player();
    if (!p) return kInvalidEntity;
    const Vec3 frente = directionFromYaw(p->yaw);
    const float cosMax = std::cos(anguloMaxGraus * kPi / 180.0f);
    EntityId melhor = kInvalidEntity;
    float melhorDist = 1e9f;
    for (const NpcState& s : npcs.npcs()) {
        const Entity* e = world.get(s.entity);
        if (!e || !e->combate.vivo || s.emCombate || s.def.mob) continue;  // [mobs] mob não conversa  // [combate] não conversa no meio da briga
        const Vec3 delta{e->pos.x - p->pos.x, 0.0f, e->pos.z - p->pos.z};
        const float dist = std::max(0.0f, lengthXZ(delta) - e->raio);
        if (dist > alcance || dist >= melhorDist) continue;
        if (dist > alcanceSemAngulo && dot(normalizeXZ(delta), frente) < cosMax) continue;
        melhor = s.entity;
        melhorDist = dist;
    }
    return melhor;
}

bool Conversation::begin(World& world, NpcSystem& npcs, const DialogueRegistry& dialogos,
                         EntityId npc, FactionSystem* faccoes, std::set<std::string>* flags,
                         QuestLog* missoes, Reputation* reputacao) {
    if (active()) end(npcs);
    NpcState* s = npcs.find(npc);
    const Entity* e = world.get(npc);
    const Entity* p = world.player();
    if (!s || !e || !p) return false;
    // Atitude na hora (pode ter mudado desde o último passo da IA).
    if (faccoes) s->atitude = faccoes->attitude(e->faccaoId, p->faccaoId);
    const DialogueDef* def = dialogos.find(NpcSystem::dialogueIdFor(*s));
    if (!def) return false;

    if (missoes) missoes->onTalk(s->def.id);  // [missoes] antes das condições do diálogo
    DialogueContext ctx;
    ctx.faccoes = faccoes;
    ctx.flags = flags;
    ctx.missoes = missoes;
    ctx.reputacao = reputacao;  // [reputacao]
    ctx.nomeJogador = p->nome;
    ctx.racaJogador = p->racaId;
    ctx.faccaoJogador = p->faccaoId;
    ctx.nomeNpc = e->nome;
    ctx.racaNpc = e->racaId;
    ctx.faccaoNpc = e->faccaoId;
    if (!session_.start(*def, ctx)) return false;
    npc_ = npc;
    npcs.setInDialogue(npc, true);
    return true;
}

bool Conversation::choose(size_t i, NpcSystem& npcs) {
    if (!session_.escolher(i)) return false;
    if (!session_.active()) end(npcs);
    return true;
}

void Conversation::end(NpcSystem& npcs) {
    session_.end();
    if (npc_ != kInvalidEntity) npcs.setInDialogue(npc_, false);
    npc_ = kInvalidEntity;
}

} // namespace warlock
