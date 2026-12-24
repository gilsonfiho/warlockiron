#include "mob/MobSystem.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

void MobSystem::clear() {
    mobsVivos_.clear();
    pendentes_.clear();
    recompensas_.clear();
    removidos_.clear();
}

void MobSystem::populate(World& world, NpcSystem& npcs) {
    if (!mobs_) return;
    const auto& areas = mobs_->areas();
    for (int i = 0; i < static_cast<int>(areas.size()); ++i) {
        if (areas[static_cast<size_t>(i)].mundo != mundo_) continue;  // [eldoria] área de outro mundo
        int falta = areas[static_cast<size_t>(i)].max - countInArea(i) - pendingInArea(i);
        while (falta-- > 0) {
            // Sem ponto bom agora: a vaga tenta de novo em alguns segundos.
            if (!trySpawnInArea(world, npcs, i)) pendentes_.push_back({i, 2.0f});
        }
    }
}

EntityId MobSystem::spawnMob(World& world, NpcSystem& npcs, const MobDef& def, const Vec3& pos, int area) {
    if (!mobs_) return kInvalidEntity;
    const EntityId id = npcs.spawn(world, mobs_->toNpcDef(def), pos);
    Entity* e = world.get(id);
    if (!e) return kInvalidEntity;
    e->mobId = def.id;
    e->progresso.nivel = def.nivel;
    e->stats.vidaMax = e->stats.vida = mobs_->vidaNoNivel(def);
    e->stats.energiaMax = e->stats.energia = def.energia;
    if (def.velocidade > 0.0f) e->velocidade = def.velocidade;
    e->altura *= def.escala;
    e->raio = def.raio > 0.0f ? def.raio : e->raio * def.escala;
    e->escala *= def.escala;
    e->combate.arma = def.arma;
    e->combate.multDano = mobs_->danoNoNivel(def);
    e->combate.defesa = def.defesa;     // [#82]
    e->elevacao = def.voo;              // [#82] só visual
    e->combate.renasce = false;  // quem repõe é o spawner, longe do jogador
    mobsVivos_.push_back({id, def.id, area});
    return id;
}

const MobDef* MobSystem::pickMob(const MobArea& a) {
    float total = 0.0f;
    for (const auto& e : a.mobs) total += e.peso;
    float r = rng_.range(0.0f, total);
    for (const auto& e : a.mobs) {
        if (r < e.peso) return mobs_->find(e.mob);
        r -= e.peso;
    }
    return mobs_->find(a.mobs.back().mob);
}

bool MobSystem::trySpawnInArea(World& world, NpcSystem& npcs, int area) {
    if (!mobs_ || !escolherPonto_) return false;
    const MobArea& a = mobs_->areas()[static_cast<size_t>(area)];
    if (a.mundo != mundo_) return false;  // [eldoria]
    const MobRules& g = mobs_->regras();
    const float distMin = a.distanciaMinJogador >= 0.0f ? a.distanciaMinJogador : g.distanciaMinJogador;
    const Entity* p = world.player();
    for (int t = 0; t < std::max(1, g.tentativasPonto); ++t) {
        const Vec3 pos = escolherPonto_(a.distrito, rng_);
        if (p && distanceXZ(pos, p->pos) < distMin) continue;
        if (temSeguro_ && distanceXZ(pos, seguro_) < distMin) continue;
        const MobDef* def = pickMob(a);
        if (!def) return false;
        return spawnMob(world, npcs, *def, pos, area) != kInvalidEntity;
    }
    return false;
}

void MobSystem::update(World& world, NpcSystem& npcs, float dt) {
    if (!mobs_) return;
    const MobRules& g = mobs_->regras();
    // Corpos: depois de tempo_corpo saem do mundo e a vaga entra na fila.
    for (size_t i = 0; i < mobsVivos_.size();) {
        const MobInstance m = mobsVivos_[i];
        const Entity* e = world.get(m.entity);
        if (e && (e->combate.vivo || e->combate.tempoMorto < g.tempoCorpo)) {
            ++i;
            continue;
        }
        if (e) world.remove(m.entity);
        npcs.remove(m.entity);
        removidos_.push_back(m.entity);
        if (m.area >= 0) pendentes_.push_back({m.area, mobs_->areas()[static_cast<size_t>(m.area)].respawn});
        mobsVivos_.erase(mobsVivos_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    // Vagas: renascem num ponto do distrito longe do jogador.
    for (size_t i = 0; i < pendentes_.size();) {
        Pendente& p = pendentes_[i];
        p.tempo -= dt;
        if (p.tempo > 0.0f) {
            ++i;
            continue;
        }
        if (trySpawnInArea(world, npcs, p.area)) {
            pendentes_.erase(pendentes_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            p.tempo = 2.0f;  // jogador perto de tudo: tenta de novo depois
            ++i;
        }
    }
}

bool MobSystem::despawn(World& world, NpcSystem& npcs, EntityId id) {
    for (size_t i = 0; i < mobsVivos_.size(); ++i) {
        if (mobsVivos_[i].entity != id) continue;
        world.remove(id);
        npcs.remove(id);
        removidos_.push_back(id);
        mobsVivos_.erase(mobsVivos_.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

bool MobSystem::onDeath(World& world, const CombatEvent& ev) {
    if (ev.tipo != CombatEventType::Morte || !mobs_) return false;
    const MobInstance* inst = find(ev.alvo);
    if (!inst) return false;
    const MobDef* def = mobs_->find(inst->mob);
    if (!def) return false;
    MobReward r;
    r.mob = def->id;
    r.nome = def->nome;
    r.nivel = def->nivel;
    r.matador = ev.atacante;
    r.xp = def->xp;
    r.pos = ev.pos;
    // Mob mais forte que o matador vale mais; bem mais fraco, quase nada (progressao.json).
    const Entity* k = world.get(ev.atacante);
    const GameData* d = world.data();
    if (k && d && !d->progressao.empty()) {
        const float mult = d->progressao.multiplicadorAbate(def->nivel, k->progresso.nivel);
        r.xp = static_cast<int>(std::lround(static_cast<float>(def->xp) * mult));
    }
    if (drops_ && !def->drops.empty()) {
        // [#95] o saque depende de onde e de quem: mundo, origem, distrito e nível do mob.
        DropContext ctx;
        ctx.mundo = mundo_;
        ctx.origem = mobOriginName(def->origem);
        ctx.distrito = def->distrito;
        ctx.nivel = def->nivel;
        const bool doJogador = ev.atacante != kInvalidEntity && ev.atacante == world.playerId();
        r.itens = drops_->roll(def->drops, ctx, rng_, doJogador ? pity_ : nullptr);
        r.chefe = def->chefe;
    }
    recompensas_.push_back(std::move(r));
    return true;
}

std::vector<MobReward> MobSystem::takeRewards() {
    std::vector<MobReward> out;
    out.swap(recompensas_);
    return out;
}

std::vector<EntityId> MobSystem::takeRemoved() {
    std::vector<EntityId> out;
    out.swap(removidos_);
    return out;
}

const MobInstance* MobSystem::find(EntityId id) const {
    for (const auto& m : mobsVivos_) {
        if (m.entity == id) return &m;
    }
    return nullptr;
}

int MobSystem::countInArea(int area) const {
    return static_cast<int>(std::count_if(mobsVivos_.begin(), mobsVivos_.end(),
                                          [area](const MobInstance& m) { return m.area == area; }));
}

int MobSystem::pendingInArea(int area) const {
    return static_cast<int>(std::count_if(pendentes_.begin(), pendentes_.end(),
                                          [area](const Pendente& p) { return p.area == area; }));
}

} // namespace warlock
