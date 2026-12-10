#include "combat/CombatSystem.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

const CombatDefs& CombatSystem::defs(const World& world) const {
    static const CombatDefs kPadrao;
    const GameData* d = world.data();
    return d ? d->combate : kPadrao;
}

const WeaponDef& CombatSystem::weaponFor(const World& world, const Entity& e) const {
    const CombatDefs& c = defs(world);
    if (!e.combate.arma.empty() && c.find(e.combate.arma)) return c.weapon(e.combate.arma);
    const GameData* d = world.data();
    const RaceDef* r = d ? d->racas.find(e.racaId) : nullptr;
    return c.weapon(r ? r->combate.arma : std::string());
}

float CombatSystem::computeDamage(const World& world, const Entity& atacante, const Entity& alvo) const {
    const CombatRules& g = defs(world).regras;
    const WeaponDef& w = weaponFor(world, atacante);
    const GameData* d = world.data();
    const RaceDef* ra = d ? d->racas.find(atacante.racaId) : nullptr;
    const RaceDef* rb = d ? d->racas.find(alvo.racaId) : nullptr;

    float dano = w.dano;
    if (ra) {
        dano *= 1.0f + static_cast<float>(ra->atributos.forca - 5) * g.bonusForca;
        dano *= ra->combate.dano;
    }
    dano *= atacante.combate.multDano;  // [mobs] nível do mob
    if (rb) {
        const float res = clampf(rb->combate.resistencia(w.tipo), g.fraquezaMax, g.resistenciaMax);
        dano *= 1.0f - res;
    }
    return std::max(g.danoMinimo, dano);
}

bool CombatSystem::canHarm(const World& world, const Entity& atacante, const Entity& alvo) const {
    if (atacante.id == alvo.id || !atacante.combate.vivo || !alvo.combate.vivo) return false;
    // Luta entre jogador e NPC; mobs não brigam entre si nem com os NPCs.
    const Entity* npc = nullptr;
    const Entity* jogador = nullptr;
    if (atacante.kind == EntityKind::Player && alvo.kind == EntityKind::Npc) {
        jogador = &atacante;
        npc = &alvo;
    } else if (atacante.kind == EntityKind::Npc && alvo.kind == EntityKind::Player) {
        jogador = &alvo;
        npc = &atacante;
    } else {
        return false;
    }
    if (!npc->mobId.empty()) return true;  // [mobs] sempre hostil ao jogador
    const GameData* d = world.data();
    const Attitude a = d ? d->faccoes.attitude(npc->faccaoId, jogador->faccaoId) : Attitude::Hostil;
    if (a == Attitude::Hostil) return true;
    // Neutro só apanha se a regra permitir e se o golpe for do jogador.
    return a == Attitude::Neutro && atacante.kind == EntityKind::Player && defs(world).regras.atacarNeutros;
}

bool CombatSystem::canAttack(const World& world, const Entity& e) const {
    return e.combate.vivo && e.combate.recarga <= 0.0f &&
           e.stats.energia >= weaponFor(world, e).custoEnergia;
}

EntityId CombatSystem::attack(World& world, EntityId atacanteId, const float* mira, bool* golpeou) {
    if (golpeou) *golpeou = false;
    Entity* a = world.get(atacanteId);
    if (!a || !canAttack(world, *a)) return kInvalidEntity;
    const WeaponDef& w = weaponFor(world, *a);
    if (mira) a->yaw = *mira;

    a->combate.recarga = w.recarga;
    a->combate.travaGolpe = w.travaGolpe;
    a->combate.golpes++;
    a->stats.energia = std::max(0.0f, a->stats.energia - w.custoEnergia);
    if (golpeou) *golpeou = true;

    const Vec3 frente = directionFromYaw(a->yaw);
    const float cosMax = std::cos(w.angulo * 0.5f * kPi / 180.0f);
    const Vec3 peito{0.0f, 1.0f, 0.0f};
    Entity* melhor = nullptr;
    float melhorDist = 1e9f;
    for (Entity& b : world.entities()) {
        if (!canHarm(world, *a, b)) continue;
        if (std::fabs(b.pos.y - a->pos.y) > 1.5f) continue;
        const Vec3 delta{b.pos.x - a->pos.x, 0.0f, b.pos.z - a->pos.z};
        const float centro = lengthXZ(delta);
        const float dist = std::max(0.0f, centro - a->raio - b.raio);
        if (dist > w.alcance || dist >= melhorDist) continue;
        // Colado no atacante não precisa estar no cone.
        if (centro > 0.05f && dist > 0.15f && dot(delta / centro, frente) < cosMax) continue;
        if (world.raycast(a->pos + peito, b.pos + peito) <= 1.0f) continue;  // parede no meio
        melhor = &b;
        melhorDist = dist;
    }
    if (!melhor) return kInvalidEntity;
    // Golpe certeiro: vira para o alvo (o golpe "puxa" o corpo).
    a->yaw = yawFromDirection(melhor->pos - a->pos);
    applyDamage(world, *melhor, computeDamage(world, *a, *melhor), a->id);
    return melhor->id;
}

void CombatSystem::applyDamage(World& world, Entity& alvo, float dano, EntityId atacante) {
    if (!alvo.combate.vivo || dano <= 0.0f) return;
    alvo.stats.vida = std::max(0.0f, alvo.stats.vida - dano);
    alvo.combate.desdeDano = 0.0f;
    alvo.combate.ultimoDano = dano;
    alvo.combate.ultimoAgressor = atacante;
    alvo.combate.danos++;
    eventos_.push_back({CombatEventType::Acerto, atacante, alvo.id, dano, alvo.pos});
    if (alvo.stats.vida <= 0.0f) kill(world, alvo, atacante);
}

void CombatSystem::kill(World& world, Entity& alvo, EntityId atacante) {
    (void)world;
    alvo.combate.vivo = false;
    alvo.combate.tempoMorto = 0.0f;
    alvo.combate.travaGolpe = 0.0f;
    alvo.input = MoveInput{};
    alvo.vel = Vec3{0.0f, alvo.vel.y, 0.0f};
    const CombatEvent ev{CombatEventType::Morte, atacante, alvo.id, 0.0f, alvo.pos};
    eventos_.push_back(ev);
    if (onKill) onKill(ev);
}

void CombatSystem::respawn(World& world, Entity& e) {
    const CombatRules& g = defs(world).regras;
    if (e.kind == EntityKind::Player) {
        e.pos = respawn_;
        e.yaw = respawnYaw_;
    } else if (e.combate.temCasa) {
        e.pos = e.combate.casa;
    }
    e.vel = Vec3{};
    e.input = MoveInput{};
    e.stats.vida = std::max(1.0f, e.stats.vidaMax * clampf(g.vidaAoRenascer, 0.0f, 1.0f));
    e.stats.energia = e.stats.energiaMax;
    e.combate.vivo = true;
    e.combate.tempoMorto = 0.0f;
    e.combate.recarga = 0.0f;
    e.combate.desdeDano = 1e9f;
    e.combate.ultimoAgressor = kInvalidEntity;
    e.combate.renascimentos++;
    eventos_.push_back({CombatEventType::Renascer, kInvalidEntity, e.id, 0.0f, e.pos});
}

void CombatSystem::update(World& world, float dt) {
    const CombatRules& g = defs(world).regras;
    for (Entity& e : world.entities()) {
        CombatState& c = e.combate;
        c.recarga = std::max(0.0f, c.recarga - dt);
        c.travaGolpe = std::max(0.0f, c.travaGolpe - dt);
        c.desdeDano += dt;
        if (!c.vivo) {
            c.tempoMorto += dt;
            const float espera = e.kind == EntityKind::Player ? g.tempoRenascer : g.tempoRenascerNpc;
            if (c.renasce && c.tempoMorto >= espera) respawn(world, e);  // [mobs] mob: o spawner repõe
            continue;
        }
        if (c.desdeDano >= g.esperaRegen && e.stats.vida < e.stats.vidaMax) {
            e.stats.vida = std::min(e.stats.vidaMax, e.stats.vida + g.regenVida * dt);
        }
    }
}

std::vector<CombatEvent> CombatSystem::takeEvents() {
    std::vector<CombatEvent> out;
    out.swap(eventos_);
    return out;
}

} // namespace warlock
