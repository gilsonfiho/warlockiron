#include "ability/AbilitySystem.hpp"

#include <algorithm>
#include <cmath>

#include "ability/SkillTree.hpp"

namespace warlock {

namespace {
const AbilityDatabase* db(const World& world) {
    const GameData* d = world.data();
    return d ? &d->habilidades : nullptr;
}

// Grava as teclas inteiras: a partir da primeira troca a escolha é do jogador.
void gravaTeclas(Entity& e, const std::vector<const AbilityDef*>& teclas) {
    e.progresso.habilidadesEquipadas.clear();
    for (const AbilityDef* a : teclas) e.progresso.habilidadesEquipadas.push_back(a ? a->id : std::string());
}
} // namespace

AbilityMods AbilitySystem::mods(const World& world, const Entity& e) {
    AbilityMods m;
    const AbilityDatabase* d = db(world);
    if (!d || e.kind != EntityKind::Player) return m;
    m = SkillTree::mods(*world.data(), e);
    m.add(d->passives(e.racaId, e.progresso.nivel));
    for (const AbilityBuff& b : e.habilidades.buffs) {
        if (const AbilityDef* a = d->find(b.id)) m.add(a->efeito);
    }
    return m;
}

float AbilitySystem::cost(const World& world, const Entity& e, const AbilityDef& a) {
    return a.deItem() ? a.custo : a.custo * mods(world, e).multCusto;
}

float AbilitySystem::recharge(const World& world, const Entity& e, const AbilityDef& a) {
    return a.deItem() ? a.recarga : a.recarga * mods(world, e).multRecarga;
}

float AbilitySystem::cooldown(const Entity& e, const std::string& id) {
    auto it = e.habilidades.recargas.find(id);
    return it == e.habilidades.recargas.end() ? 0.0f : it->second;
}

float AbilitySystem::buffLeft(const Entity& e, const std::string& id) {
    for (const AbilityBuff& b : e.habilidades.buffs) {
        if (b.id == id) return b.tempo;
    }
    return 0.0f;
}

void AbilitySystem::refresh(const World& world, Entity& e) {
    const AbilityMods m = mods(world, e);
    e.combate.multDanoHabil = m.multDano;
    e.combate.reducaoDano = m.reducaoDano;
    e.combate.multVelocidade = m.multVelocidade;
    e.combate.invulneravel = m.invulneravel;
    e.combate.criticoHabil = m.critico;
}

AbilityResult AbilitySystem::useSlot(World& world, CombatSystem& combat, EntityId id, int slot, const float* mira) {
    const Entity* e = world.get(id);
    const AbilityDatabase* d = db(world);
    if (!e || !d) return AbilityResult::Inexistente;
    const auto teclas = loadout(world, *e);
    if (slot < 0 || slot >= static_cast<int>(teclas.size()) || !teclas[static_cast<size_t>(slot)]) {
        return AbilityResult::Inexistente;
    }
    return use(world, combat, id, teclas[static_cast<size_t>(slot)]->id, mira);
}

std::vector<const AbilityDef*> AbilitySystem::loadout(const World& world, const Entity& e) {
    const AbilityDatabase* d = db(world);
    if (!d) return {};
    return d->loadout(e.racaId, e.classeId, e.classeEscolhida, e.progresso.habilidadesEquipadas);
}

bool AbilitySystem::equip(const World& world, Entity& e, const std::string& habId, int slot) {
    const AbilityDatabase* d = db(world);
    const AbilityDef* a = d ? d->find(habId) : nullptr;
    if (!a || a->tipo != AbilityKind::Ativa || !a->permite(e.racaId, e.classeId) || e.progresso.nivel < a->nivel) return false;
    auto teclas = loadout(world, e);
    if (slot < 0 || slot >= static_cast<int>(teclas.size())) return false;
    const auto antes = std::find(teclas.begin(), teclas.end(), a);
    if (antes != teclas.end()) std::swap(*antes, teclas[static_cast<size_t>(slot)]);
    else teclas[static_cast<size_t>(slot)] = a;
    gravaTeclas(e, teclas);
    return true;
}

bool AbilitySystem::unequip(const World& world, Entity& e, int slot) {
    auto teclas = loadout(world, e);
    if (slot < 0 || slot >= static_cast<int>(teclas.size()) || !teclas[static_cast<size_t>(slot)]) return false;
    teclas[static_cast<size_t>(slot)] = nullptr;
    gravaTeclas(e, teclas);
    return true;
}

AbilityResult AbilitySystem::use(World& world, CombatSystem& combat, EntityId id, const std::string& habId,
                                 const float* mira) {
    Entity* e = world.get(id);
    const AbilityDatabase* d = db(world);
    if (!e || !d) return AbilityResult::Inexistente;
    const AbilityDef* a = d->find(habId);
    // raca "item": habilidade disparada por um consumível (sem custo nem recarga própria)
    if (!a || (!a->permite(e->racaId, e->classeId) && !a->deItem())) return AbilityResult::Inexistente;
    if (a->tipo == AbilityKind::Passiva) return AbilityResult::Passiva;
    if (!e->combate.vivo) return AbilityResult::Morto;
    if (e->progresso.nivel < a->nivel) return AbilityResult::Bloqueada;
    if (cooldown(*e, a->id) > 0.0f || e->combate.atordoado > 0.0f) return AbilityResult::Recarga;
    const float custo = cost(world, *e, *a);
    const float recarga = recharge(world, *e, *a);
    if (e->stats.energia < custo) return AbilityResult::SemEnergia;

    e->stats.energia -= custo;
    if (recarga > 0.0f) e->habilidades.recargas[a->id] = recarga;
    e->habilidades.usos++;
    e->habilidades.ultima = a->id;
    if (mira) e->yaw = *mira;

    const AbilityEffect& f = a->efeito;
    const Vec3 frente = directionFromYaw(e->yaw);
    if (f.impulso > 0.0f) {
        e->vel.x += frente.x * f.impulso;
        e->vel.z += frente.z * f.impulso;
    }
    if (f.cura > 0.0f) e->stats.vida = std::min(e->stats.vidaMax, e->stats.vida + f.cura);
    if (f.energia > 0.0f) e->stats.energia = std::min(e->stats.energiaMax, e->stats.energia + f.energia);
    if (f.duracao > 0.0f && f.temBonus()) {
        auto& buffs = e->habilidades.buffs;
        buffs.erase(std::remove_if(buffs.begin(), buffs.end(), [&](const AbilityBuff& b) { return b.id == a->id; }),
                    buffs.end());
        buffs.push_back({a->id, f.duracao});
    }
    refresh(world, *e);

    if (f.temAlvo()) {
        float escala = 1.0f + d->regras().escalaPorNivel * static_cast<float>(std::max(0, e->progresso.nivel - 1));
        if (!a->deItem()) escala *= mods(world, *e).multHabilidade;
        const float cosMax = std::cos(std::min(f.angulo, 359.0f) * 0.5f * kPi / 180.0f);
        const Vec3 peito{0.0f, 1.0f, 0.0f};
        const float alcance = f.raio > 0.0f ? f.raio : f.alcance;
        // Alvos escolhidos antes do dano: matar um não muda a lista.
        std::vector<EntityId> alvos;
        for (const Entity& b : world.entities()) {
            if (!combat.canHarm(world, *e, b)) continue;
            if (std::fabs(b.pos.y - e->pos.y) > 2.0f) continue;
            const Vec3 delta{b.pos.x - e->pos.x, 0.0f, b.pos.z - e->pos.z};
            const float centro = lengthXZ(delta);
            if (std::max(0.0f, centro - e->raio - b.raio) > alcance) continue;
            if (f.raio <= 0.0f && centro > 0.05f && dot(delta / centro, frente) < cosMax) continue;
            if (world.raycast(e->pos + peito, b.pos + peito) <= 1.0f) continue;
            alvos.push_back(b.id);
        }
        for (EntityId bid : alvos) {
            Entity* b = world.get(bid);
            if (!b) continue;
            if (f.marca > 0.0f) {
                b->combate.marca = f.marca;
                b->combate.marcaTempo = f.duracao > 0.0f ? f.duracao : d->regras().marcaPadrao;
            }
            const float vidaAntes = b->stats.vida;
            if (f.dano > 0.0f) combat.applyAbilityDamage(world, *e, *b, f.dano * escala, f.tipoDano, a->nome);
            else b->combate.ultimoAgressor = e->id;  // marca/atordoa sem dano também provoca
            if (f.atordoa > 0.0f && b->combate.vivo) {
                b->combate.atordoado = std::max(b->combate.atordoado, f.atordoa);
                b->combate.travaGolpe = std::max(b->combate.travaGolpe, f.atordoa);
            }
            // [#148] efeitos de combate.json, na proporção do dano que entrou
            for (const AbilityStatus& s : f.aplica) {
                combat.applyEffect(world, *e, *b, s.efeito, std::max(0.0f, vidaAntes - b->stats.vida), s.potencia);
            }
        }
    }
    return AbilityResult::Ok;
}

void AbilitySystem::update(World& world, float dt) {
    for (Entity& e : world.entities()) {
        CombatState& c = e.combate;
        if (c.marcaTempo > 0.0f) {
            c.marcaTempo = std::max(0.0f, c.marcaTempo - dt);
            if (c.marcaTempo <= 0.0f) c.marca = 0.0f;
        }
        if (e.kind != EntityKind::Player) continue;
        AbilityState& h = e.habilidades;
        for (auto& [id, t] : h.recargas) t = std::max(0.0f, t - dt);
        for (AbilityBuff& b : h.buffs) b.tempo -= dt;
        h.buffs.erase(std::remove_if(h.buffs.begin(), h.buffs.end(), [](const AbilityBuff& b) { return b.tempo <= 0.0f; }),
                      h.buffs.end());
        refresh(world, e);
        if (!c.vivo) continue;
        const AbilityMods m = mods(world, e);
        if (m.regenVida > 0.0f) e.stats.vida = std::min(e.stats.vidaMax, e.stats.vida + m.regenVida * dt);
        if (m.regenEnergia > 0.0f) e.stats.energia = std::min(e.stats.energiaMax, e.stats.energia + m.regenEnergia * dt);
    }
}

} // namespace warlock
