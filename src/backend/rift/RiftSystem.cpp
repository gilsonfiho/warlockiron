#include "rift/RiftSystem.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

void RiftSystem::reset(uint64_t seed) {
    ativas_.clear();
    eventos_.clear();
    rng_.reseed(seed);
    espera_ = rifts_ ? rifts_->regras().primeiraEspera : 0.0f;
}

void RiftSystem::rearmar() {
    const RiftRules& g = rifts_->regras();
    espera_ = rng_.range(g.intervaloMin, g.intervaloMax);
}

const RiftDef* RiftSystem::sortear() {
    float total = 0.0f;
    for (const RiftDef& f : rifts_->all()) {
        if (f.mundo == mundo_) total += f.peso;
    }
    if (total <= 0.0f) return nullptr;
    float r = rng_.range(0.0f, total);
    const RiftDef* ultima = nullptr;
    for (const RiftDef& f : rifts_->all()) {
        if (f.mundo != mundo_) continue;
        ultima = &f;
        if (r < f.peso) return &f;
        r -= f.peso;
    }
    return ultima;
}

// Portal que respeita a distância ao jogador e ainda não tem fenda.
int RiftSystem::escolherSite(const World& world) {
    const RiftRules& g = rifts_->regras();
    const Entity* p = world.player();
    std::vector<int> bons;
    for (int i = 0; i < static_cast<int>(sites_.size()); ++i) {
        bool ocupado = false;
        for (const ActiveRift& a : ativas_) ocupado = ocupado || a.site.portal == sites_[static_cast<size_t>(i)].portal;
        if (ocupado || sites_[static_cast<size_t>(i)].selado) continue;
        if (p) {
            const float d = distanceXZ(sites_[static_cast<size_t>(i)].pos, p->pos);
            if (d < g.distanciaMinJogador) continue;
            if (g.distanciaMaxJogador > 0.0f && d > g.distanciaMaxJogador) continue;
        }
        bons.push_back(i);
    }
    if (bons.empty()) return -1;
    // Portais instáveis (#46) são os preferidos; os estáveis só entram se não houver nenhum
    // ou se o sorteio de preferência falhar (Eldoria só tem o portal-âncora, que é estável).
    std::vector<int> instaveis;
    for (int i : bons) {
        if (sites_[static_cast<size_t>(i)].instavel) instaveis.push_back(i);
    }
    if (!instaveis.empty() && rng_.chance(g.preferenciaInstavel)) bons = std::move(instaveis);
    return bons[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(bons.size()) - 1))];
}

bool RiftSystem::open(World& world, MobSystem& mobs, NpcSystem& npcs, const std::string& id, int siteIndex) {
    if (!rifts_ || !mobs_ || sites_.empty()) return false;
    if (static_cast<int>(ativas_.size()) >= rifts_->regras().maxSimultaneas) return false;
    const RiftDef* def = rifts_->find(id);
    if (!def) return false;
    if (siteIndex < 0) siteIndex = escolherSite(world);
    if (siteIndex < 0 || siteIndex >= static_cast<int>(sites_.size())) return false;

    ActiveRift a;
    a.def = def;
    a.site = sites_[static_cast<size_t>(siteIndex)];
    a.restante = rifts_->regras().duracao;
    const float raio = rifts_->regras().raioOnda;
    auto nascer = [&](const std::string& mob, float r) {
        const MobDef* m = mobs_->find(mob);
        if (!m) return kInvalidEntity;
        const float ang = rng_.range(0.0f, 6.2831853f);
        Vec3 pos{a.site.pos.x + std::cos(ang) * r, 0.0f, a.site.pos.z + std::sin(ang) * r};
        pos.y = world.groundHeight(pos);
        return mobs.spawnMob(world, npcs, *m, pos, -1);
    };
    for (const RiftWaveEntry& w : def->onda) {
        const int n = rng_.rangeInt(w.min, w.max);
        for (int i = 0; i < n; ++i) {
            const EntityId e = nascer(w.mob, rng_.range(raio * 0.35f, raio));
            if (e != kInvalidEntity) a.onda.push_back(e);
        }
    }
    if (!def->guardiao.empty() && rng_.chance(def->chanceGuardiao)) {
        a.guardiao = nascer(def->guardiao, raio * 0.3f);
        if (a.guardiao != kInvalidEntity) a.onda.push_back(a.guardiao);
    }
    if (a.onda.empty()) return false;
    a.total = static_cast<int>(a.onda.size());

    RiftEvent ev;
    ev.tipo = RiftEvent::Tipo::Abriu;
    ev.def = def;
    ev.site = a.site;
    ev.temGuardiao = a.guardiao != kInvalidEntity;
    eventos_.push_back(std::move(ev));
    ativas_.push_back(std::move(a));
    return true;
}

int RiftSystem::restantes(const World& world, const ActiveRift& r) const {
    int n = 0;
    for (EntityId id : r.onda) {
        const Entity* e = world.get(id);
        if (e && e->combate.vivo) ++n;
    }
    return n;
}

void RiftSystem::update(World& world, MobSystem& mobs, NpcSystem& npcs, float dt) {
    if (!rifts_ || !mobs_) return;
    const RiftRules& g = rifts_->regras();

    for (size_t i = 0; i < ativas_.size();) {
        ActiveRift& a = ativas_[i];
        a.restante -= dt;
        const int vivos = restantes(world, a);
        const bool guardiaoVivo = a.guardiao != kInvalidEntity && world.get(a.guardiao) && world.get(a.guardiao)->combate.vivo;
        const bool venceu = vivos == 0 || (a.guardiao != kInvalidEntity && !guardiaoVivo);
        if (venceu || a.restante <= 0.0f) {
            RiftEvent ev;
            ev.def = a.def;
            ev.site = a.site;
            if (venceu) {
                ev.tipo = RiftEvent::Tipo::Fechou;
                ev.xp = a.def->recompensa.xp;
                if (drops_ && !a.def->recompensa.drops.empty()) {
                    // [#95] a fenda paga conforme o tipo, o mundo, o nível da onda e a pressa: fechar
                    // com tempo de sobra liberta o bônus de conclusão rápida das tabelas fenda_*.
                    DropContext ctx;
                    ctx.mundo = a.def->mundo;
                    ctx.origem = mobOriginName(a.def->origem);
                    ctx.distrito = a.site.distrito;
                    ctx.nivel = 1;
                    for (const RiftWaveEntry& w : a.def->onda) {
                        if (const MobDef* m = mobs_->find(w.mob)) ctx.nivel = std::max(ctx.nivel, m->nivel);
                    }
                    ctx.tempoRestante = g.duracao > 0.0f ? clampf(a.restante / g.duracao, 0.0f, 1.0f) : 0.0f;
                    ev.itens = drops_->roll(a.def->recompensa.drops, ctx, rng_, pity_);
                }
                ++fechadas_;
            } else {
                ev.tipo = RiftEvent::Tipo::Expirou;
            }
            // Quem sobrou volta pelo portal: some sem recompensa (o MobSystem limpa as vagas).
            for (EntityId id : a.onda) {
                const Entity* e = world.get(id);
                if (e && e->combate.vivo) world.remove(id);
            }
            eventos_.push_back(std::move(ev));
            ativas_.erase(ativas_.begin() + static_cast<std::ptrdiff_t>(i));
            rearmar();
            continue;
        }
        ++i;
    }

    if (!habilitado_ || static_cast<int>(ativas_.size()) >= g.maxSimultaneas) return;
    espera_ -= dt;
    if (espera_ > 0.0f) return;
    // Sorteio: chance de abrir; se falhar (ou não houver portal bom), tenta de novo no próximo intervalo.
    bool abriu = false;
    if (rng_.chance(g.chance)) {
        if (const RiftDef* def = sortear()) abriu = open(world, mobs, npcs, def->id);
    }
    if (abriu) {
        espera_ = g.intervaloMax;  // rearmado de verdade quando a fenda fechar
    } else {
        rearmar();
    }
}

std::vector<RiftEvent> RiftSystem::takeEvents() {
    std::vector<RiftEvent> out;
    out.swap(eventos_);
    return out;
}

} // namespace warlock
