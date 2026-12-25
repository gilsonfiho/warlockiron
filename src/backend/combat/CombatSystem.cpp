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

float CombatSystem::computeDamage(const World& world, const Entity& atacante, const Entity& alvo,
                                  const StrikeDef* golpe) const {
    const WeaponDef& w = weaponFor(world, atacante);
    return finishDamage(world, atacante, alvo, rawDamage(world, atacante, w, golpe), w.tipo);
}

float CombatSystem::rawDamage(const World& world, const Entity& atacante, const WeaponDef& w,
                              const StrikeDef* golpe) const {
    const CombatRules& g = defs(world).regras;
    const GameData* d = world.data();
    const RaceDef* ra = d ? d->racas.find(atacante.racaId) : nullptr;

    float dano = w.dano + std::max(0.0f, atacante.combate.bonusDano);  // [armas] bônus do equipamento
    if (ra) {
        const ClassTraits classe = classTraits(d->classes, atacante);  // [classes]
        const int forca = std::max(0, ra->atributos.forca + classe.atributos.forca);
        dano *= 1.0f + static_cast<float>(forca - 5) * g.bonusForca;
        dano *= ra->combate.dano;
        if (classe.def) dano *= classe.def->dano;
    }
    dano *= atacante.combate.multDano;  // [mobs] nível do mob
    if (golpe) dano *= golpe->multDano;  // [golpes]
    const float critico = atacante.combate.critico + atacante.combate.criticoHabil;
    if (critico > 0.0f) {  // [inventario] crítico do equipamento e da árvore de habilidades
        sorteio_ ^= sorteio_ << 13;
        sorteio_ ^= sorteio_ >> 17;
        sorteio_ ^= sorteio_ << 5;
        const float sorte = static_cast<float>(sorteio_ & 0xFFFFu) / 65536.0f;
        if (sorte < clampf(critico, 0.0f, 1.0f)) dano *= g.criticoMult;
    }
    return dano;
}

float CombatSystem::finishDamage(const World& world, const Entity& atacante, const Entity& alvo, float dano,
                                 const std::string& tipo) const {
    const CombatRules& g = defs(world).regras;
    const GameData* d = world.data();
    const RaceDef* rb = d ? d->racas.find(alvo.racaId) : nullptr;
    // [habilidades] bônus do atacante, marca e redução do alvo
    dano *= std::max(0.0f, atacante.combate.multDanoHabil);
    dano *= 1.0f + std::max(0.0f, alvo.combate.marca);
    dano *= 1.0f - clampf(alvo.combate.reducaoDano, 0.0f, 0.95f);
    {  // resistência da raça + a do equipamento (item soma, o teto vale para o total)
        float base = rb ? rb->combate.resistencia(tipo) : 0.0f;
        if (const ClassDef* c = d ? d->classes.findFor(alvo.racaId, alvo.classeId) : nullptr) base += c->resistencia(tipo);  // [classes]
        const float res = clampf(base + alvo.combate.resistenciaExtra(tipo), g.fraquezaMax, g.resistenciaMax);
        dano *= 1.0f - res;
    }
    // [armas] defesa do equipamento do alvo
    // [#94] a quebra de defesa tira parte da defesa enquanto dura
    const float defesa = alvo.combate.defesa * (1.0f - clampf(alvo.combate.defesaQuebrada, 0.0f, 1.0f));
    dano *= 1.0f - clampf(defesa * g.defesaPorPonto, 0.0f, g.defesaMax);
    return std::max(g.danoMinimo, dano);
}

void CombatSystem::applyAbilityDamage(World& world, Entity& atacante, Entity& alvo, float base,
                                      const std::string& tipo, const std::string& nome) {
    golpeNome_ = nome;
    applyDamage(world, alvo, finishDamage(world, atacante, alvo, base, tipo), atacante.id);
    golpeNome_.clear();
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
    return e.combate.vivo && e.combate.recarga <= 0.0f && e.combate.atordoado <= 0.0f &&
           e.stats.energia >= weaponFor(world, e).custoEnergia;
}

StrikeChoice CombatSystem::chooseStrike(const World& world, const Entity& a, AttackInput entrada) const {
    const CombatDefs& d = defs(world);
    StrikeChoice out;
    if (d.golpes.empty()) return out;
    // [armas] o estilo da arma (espada, pesada, distância) troca os golpes e combos
    const StrikeStyle* estilo = d.findStyle(weaponFor(world, a).estilo);
    const StrikeRules& r = estilo ? estilo->regras : d.golpesRegras;
    const std::vector<ComboDef>& combos = estilo ? estilo->combos : d.combos;
    const uint8_t in = static_cast<uint8_t>(entrada);

    // Forte no ar: voadora (não entra em combo).
    if (entrada == AttackInput::Forte && !a.noChao) {
        if (const StrikeDef* s = d.findStrike(r.aereo)) {
            out.golpe = s;
            return out;
        }
    }

    auto match = [&](const std::vector<uint8_t>& seq, bool exato) -> const ComboDef* {
        for (const ComboDef& c : combos) {
            if (exato ? c.sequencia.size() != seq.size() : c.sequencia.size() <= seq.size()) continue;
            bool ok = true;
            for (size_t i = 0; i < seq.size() && ok; ++i) ok = static_cast<uint8_t>(c.sequencia[i]) == seq[i];
            if (ok) return &c;
        }
        return nullptr;
    };

    std::vector<uint8_t> seq = a.combate.comboTempo > 0.0f ? a.combate.comboSeq : std::vector<uint8_t>{};
    seq.push_back(in);
    // Sequência que não leva a combo nenhum recomeça nesta entrada.
    if (seq.size() > 1 && !match(seq, true) && !match(seq, false)) seq = {in};

    const StrikeDef* base = d.findStrike(entrada == AttackInput::Forte ? r.forte : r.leve);
    out.golpe = base;
    if (const ComboDef* c = match(seq, true)) {
        if (const StrikeDef* s = d.findStrike(c->golpe)) {
            out.golpe = s;
            out.combo = c;
        }
    }
    // Ainda dá para emendar? Senão, o combo fechou e a sequência zera.
    if (match(seq, false)) out.sequencia = std::move(seq);
    else if (!out.combo) out.sequencia = {in};
    return out;
}

Entity* CombatSystem::findTarget(World& world, const Entity& a, float alcance, float angulo) const {
    const Vec3 frente = directionFromYaw(a.yaw);
    const float cosMax = std::cos(std::min(angulo, 359.0f) * 0.5f * kPi / 180.0f);
    const Vec3 peito{0.0f, 1.0f, 0.0f};
    Entity* melhor = nullptr;
    float melhorDist = 1e9f;
    for (Entity& b : world.entities()) {
        if (!canHarm(world, a, b)) continue;
        if (std::fabs(b.pos.y - a.pos.y) > 1.5f) continue;
        const Vec3 delta{b.pos.x - a.pos.x, 0.0f, b.pos.z - a.pos.z};
        const float centro = lengthXZ(delta);
        const float dist = std::max(0.0f, centro - a.raio - b.raio);
        if (dist > alcance || dist >= melhorDist) continue;
        // Colado no atacante não precisa estar no cone.
        if (centro > 0.05f && dist > 0.15f && dot(delta / centro, frente) < cosMax) continue;
        if (world.raycast(a.pos + peito, b.pos + peito) <= 1.0f) continue;  // parede no meio
        melhor = &b;
        melhorDist = dist;
    }
    return melhor;
}

EntityId CombatSystem::attack(World& world, EntityId atacanteId, const float* mira, bool* golpeou,
                              AttackInput entrada) {
    if (golpeou) *golpeou = false;
    Entity* a = world.get(atacanteId);
    if (!a || !canAttack(world, *a)) return kInvalidEntity;
    const WeaponDef& w = weaponFor(world, *a);

    // [golpes] o golpe (murro, chute, combo, voadora) modifica a arma
    StrikeChoice escolha = chooseStrike(world, *a, entrada);
    const StrikeDef* s = escolha.golpe;
    const float custo = w.custoEnergia * (s ? s->multCusto : 1.0f);
    if (a->stats.energia < custo) return kInvalidEntity;
    // [#60] ritmo das ações do jogador: encurta recarga e trava de todo golpe dele
    // (mobs e NPCs ficam no ritmo da tabela, para não endurecer as brigas).
    const float ritmo = a->kind == EntityKind::Player ? defs(world).regras.ritmoAcoes : 1.0f;
    const float recarga = w.recarga * (s ? s->multRecarga : 1.0f) / ritmo;
    const float alcance = w.alcance + (s ? s->alcanceExtra : 0.0f);
    const float angulo = s && s->angulo > 0.0f ? s->angulo : w.angulo;
    if (mira) a->yaw = *mira;

    a->combate.recarga = recarga;
    a->combate.travaGolpe = w.travaGolpe * (s ? s->multTrava : 1.0f) / ritmo;
    a->combate.golpes++;
    a->combate.preparoTiro = a->combate.faltaSoltar = 0.0f;  // [#124]
    a->stats.energia = std::max(0.0f, a->stats.energia - custo);
    if (golpeou) *golpeou = true;
    a->combate.golpe = s ? s->id : std::string();
    a->combate.golpeAnim = static_cast<uint8_t>(s ? s->anim : StrikeAnim::Jab);
    a->combate.golpeNoAr = !a->noChao;
    a->combate.comboSeq = std::move(escolha.sequencia);
    a->combate.comboTempo = a->combate.comboSeq.empty() ? 0.0f : recarga + defs(world).golpesRegras.janelaCombo;
    if (escolha.combo) {
        a->combate.combos++;
        eventos_.push_back({CombatEventType::Combo, a->id, kInvalidEntity, 0.0f, a->pos, escolha.combo->nome});
    }

    const Vec3 frente = directionFromYaw(a->yaw);
    if (s && s->impulso > 0.0f) {  // avanço do chute / voadora
        a->vel.x += frente.x * s->impulso;
        a->vel.z += frente.z * s->impulso;
    } else if (w.impulso > 0.0f) {  // [#82] investida da arma (lobo de guerra, troll)
        a->vel.x += frente.x * w.impulso;
        a->vel.z += frente.z * w.impulso;
    }
    Entity* melhor = findTarget(world, *a, alcance, angulo);
    // Golpe certeiro: vira para o alvo (o golpe "puxa" o corpo).
    if (melhor) a->yaw = yawFromDirection(melhor->pos - a->pos);
    if (w.projetil.ativo()) {  // [#124] começa a puxar a corda; updateShots solta a flecha
        const float preparo = std::min(w.projetil.preparo * (s ? s->multRecarga : 1.0f) / ritmo, recarga * 0.8f);
        a->combate.preparoTiro = a->combate.faltaSoltar = preparo;
        tiros_.erase(std::remove_if(tiros_.begin(), tiros_.end(),
                                    [&](const PendingShot& t) { return t.atirador == a->id; }),
                     tiros_.end());
        tiros_.push_back({a->id, melhor ? melhor->id : kInvalidEntity, w.id, a->combate.golpe, a->yaw, alcance, angulo});
        return kInvalidEntity;
    }
    if (!melhor) return kInvalidEntity;
    landStrike(world, *a, *melhor, w, s, rawDamage(world, *a, w, s));
    return melhor->id;
}

void CombatSystem::landStrike(World& world, Entity& a, Entity& alvo, const WeaponDef& w, const StrikeDef* s,
                              float dano) {
    const float danoGolpe = finishDamage(world, a, alvo, dano, w.tipo);
    golpeNome_ = s ? s->nome : std::string();
    applyDamage(world, alvo, danoGolpe, a.id);
    golpeNome_.clear();
    // [#94] efeitos da arma (queimadura, choque...); o golpe forte aumenta a chance
    if (alvo.combate.vivo && !w.efeitos.empty()) {
        applyWeaponEffects(world, a, alvo, w, danoGolpe, s ? clampf(s->multDano, 1.0f, 2.0f) : 1.0f);
    }
    // [golpes] atordoa: o alvo fica sem golpear e quase parado
    if (s && s->atordoa > 0.0f && alvo.combate.vivo) {
        alvo.combate.atordoado = std::max(alvo.combate.atordoado, s->atordoa);
        alvo.combate.travaGolpe = std::max(alvo.combate.travaGolpe, s->atordoa);
    }
}

bool CombatSystem::hasStatus(const Entity& e, const std::string& id) {
    for (const StatusEffect& s : e.combate.status) {
        if (s.id == id) return true;
    }
    return false;
}

float CombatSystem::resistFactor(const World& world, const Entity& alvo, const std::string& tipo) const {
    const CombatRules& g = defs(world).regras;
    const GameData* d = world.data();
    const RaceDef* rb = d ? d->racas.find(alvo.racaId) : nullptr;
    if (!rb) return 1.0f;
    float res = rb->combate.resistencia(tipo);
    if (const ClassDef* c = d->classes.findFor(alvo.racaId, alvo.classeId)) res += c->resistencia(tipo);  // [classes]
    return 1.0f - clampf(res, g.fraquezaMax, g.resistenciaMax);
}

int CombatSystem::applyWeaponEffects(World& world, Entity& atacante, Entity& alvo, const WeaponDef& arma,
                                     float danoGolpe, float forca) {
    int aplicados = 0;
    for (const WeaponEffect& we : arma.efeitos) {
        const float chance = clampf(we.chance * forca, 0.0f, 1.0f);
        if (chance < 1.0f && !world.rng().chance(chance)) continue;
        if (!alvo.combate.vivo) break;
        if (applyEffect(world, atacante, alvo, we.id, danoGolpe, we.potencia)) ++aplicados;
    }
    return aplicados;
}

bool CombatSystem::applyEffect(World& world, Entity& atacante, Entity& alvo, const std::string& id, float danoBase,
                               float potencia) {
    const EffectDef* e = defs(world).findEffect(id);
    if (!e || !alvo.combate.vivo) return false;
    // A resistência do alvo ao tipo do efeito reduz (ou, na fraqueza, aumenta) tudo o que ele causa.
    const float res = resistFactor(world, alvo, e->tipo);
    const float pot = std::max(0.0f, potencia) * res;
    auto dano = [&](float fracao) { return std::max(0.0f, danoBase * fracao * pot); };
    auto aplicaStatus = [&](float danoTick, float forcaStatus) {
        for (StatusEffect& s : alvo.combate.status) {
            if (s.id != e->id) continue;  // já em andamento: renova e fica com o mais forte
            s.tempo = e->duracao;
            s.dano = std::max(s.dano, danoTick);
            s.forca = std::max(s.forca, forcaStatus);
            s.fonte = atacante.id;
            return;
        }
        alvo.combate.status.push_back({e->id, e->duracao, e->tick, danoTick, forcaStatus, atacante.id});
    };
    switch (e->tipoEfeito) {
    case EffectKind::Dano:
        if (e->duracao <= 0.0f) return false;
        aplicaStatus(dano(e->dano), 0.0f);
        break;
    case EffectKind::Choque: {
        golpeNome_ = e->nome;
        applyDamage(world, alvo, dano(e->dano), atacante.id);
        golpeNome_.clear();
        if (alvo.combate.vivo && e->forca > 0.0f) {
            const float s = e->forca * res;
            alvo.combate.atordoado = std::max(alvo.combate.atordoado, s);
            alvo.combate.travaGolpe = std::max(alvo.combate.travaGolpe, s);
        }
        break;
    }
    case EffectKind::Dreno:
        if (e->duracao <= 0.0f) return false;
        aplicaStatus(0.0f, e->forca * pot);
        break;
    case EffectKind::Impacto: {
        if (e->dano > 0.0f) {
            golpeNome_ = e->nome;
            applyDamage(world, alvo, dano(e->dano), atacante.id);
            golpeNome_.clear();
        }
        if (!alvo.combate.vivo) break;
        const Vec3 d{alvo.pos.x - atacante.pos.x, 0.0f, alvo.pos.z - atacante.pos.z};
        const float len = lengthXZ(d);
        if (len > 0.001f && e->impulso > 0.0f) {
            alvo.vel.x += d.x / len * e->impulso * res;
            alvo.vel.z += d.z / len * e->impulso * res;
        }
        if (e->forca > 0.0f) {
            const float s = e->forca * res;
            alvo.combate.atordoado = std::max(alvo.combate.atordoado, s);
            alvo.combate.travaGolpe = std::max(alvo.combate.travaGolpe, s);
        }
        break;
    }
    case EffectKind::QuebraDefesa:
        if (e->duracao <= 0.0f) return false;
        aplicaStatus(0.0f, clampf(e->forca * pot, 0.0f, 1.0f));
        break;
    case EffectKind::Area: {
        const Vec3 centro = alvo.pos;
        for (Entity& b : world.entities()) {
            if (b.id == alvo.id || !canHarm(world, atacante, b)) continue;
            if (lengthXZ(Vec3{b.pos.x - centro.x, 0.0f, b.pos.z - centro.z}) > e->raio + b.raio) continue;
            if (std::fabs(b.pos.y - centro.y) > 1.5f) continue;
            golpeNome_ = e->nome;
            applyDamage(world, b, std::max(0.0f, danoBase * e->dano * std::max(0.0f, potencia) * resistFactor(world, b, e->tipo)),
                        atacante.id);
            golpeNome_.clear();
        }
        break;
    }
    }
    return true;
}

void CombatSystem::tickStatus(World& world, Entity& e, float dt) {
    CombatState& c = e.combate;
    c.defesaQuebrada = 0.0f;
    if (c.status.empty()) return;
    const CombatDefs& defs = this->defs(world);
    for (size_t i = 0; i < c.status.size() && e.combate.vivo;) {
        StatusEffect& s = c.status[i];
        const EffectDef* def = defs.findEffect(s.id);
        if (!def) {
            c.status.erase(c.status.begin() + static_cast<long>(i));
            continue;
        }
        const float passo = std::min(dt, s.tempo);  // não passa do fim do efeito
        s.tempo -= dt;
        s.proximo -= passo;
        const EntityId fonte = static_cast<EntityId>(s.fonte);
        while (e.combate.vivo && s.proximo <= 0.0f) {
            s.proximo += def->tick;
            if (def->tipoEfeito == EffectKind::Dano && s.dano > 0.0f) {
                golpeNome_ = def->nome;
                applyDamage(world, e, s.dano, fonte);
                golpeNome_.clear();
            } else if (def->tipoEfeito == EffectKind::Dreno && s.forca > 0.0f) {
                const float tirado = std::min(e.stats.energia, s.forca);
                e.stats.energia -= tirado;
                if (Entity* f = world.get(fonte)) {
                    if (f->combate.vivo) f->stats.energia = std::min(f->stats.energiaMax, f->stats.energia + tirado);
                }
            }
            if (def->tick <= 0.0f) break;
        }
        if (!e.combate.vivo) break;
        if (s.tempo <= 0.0f) {
            c.status.erase(c.status.begin() + static_cast<long>(i));
            continue;
        }
        if (def->tipoEfeito == EffectKind::QuebraDefesa) c.defesaQuebrada = std::max(c.defesaQuebrada, s.forca);
        ++i;
    }
}

void CombatSystem::applyDamage(World& world, Entity& alvo, float dano, EntityId atacante) {
    if (!alvo.combate.vivo || dano <= 0.0f) return;
    if (alvo.combate.invulneravel) return;  // [habilidades] Fase de Luz
    alvo.stats.vida = std::max(0.0f, alvo.stats.vida - dano);
    alvo.combate.desdeDano = 0.0f;
    alvo.combate.ultimoDano = dano;
    alvo.combate.ultimoAgressor = atacante;
    alvo.combate.danos++;
    eventos_.push_back({CombatEventType::Acerto, atacante, alvo.id, dano, alvo.pos, golpeNome_});
    if (alvo.stats.vida <= 0.0f) kill(world, alvo, atacante);
}

void CombatSystem::kill(World& world, Entity& alvo, EntityId atacante) {
    (void)world;
    alvo.combate.vivo = false;
    alvo.combate.status.clear();  // [#94]
    alvo.combate.defesaQuebrada = 0.0f;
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
    e.combate.atordoado = 0.0f;  // [golpes]
    e.combate.comboSeq.clear();
    e.combate.comboTempo = 0.0f;
    e.combate.status.clear();  // [#94]
    e.combate.marca = 0.0f;  // [habilidades]
    e.combate.marcaTempo = 0.0f;
    e.habilidades.buffs.clear();
    e.combate.renascimentos++;
    eventos_.push_back({CombatEventType::Renascer, kInvalidEntity, e.id, 0.0f, e.pos});
}

void CombatSystem::update(World& world, float dt) {
    updateProjectiles(world, dt);  // [#124] antes dos disparos: a flecha nova começa a voar no próximo passo
    updateShots(world, dt);
    const CombatRules& g = defs(world).regras;
    for (Entity& e : world.entities()) {
        CombatState& c = e.combate;
        c.recarga = std::max(0.0f, c.recarga - dt);
        c.travaGolpe = std::max(0.0f, c.travaGolpe - dt);
        c.atordoado = std::max(0.0f, c.atordoado - dt);  // [golpes]
        if (c.comboTempo > 0.0f) {
            c.comboTempo = std::max(0.0f, c.comboTempo - dt);
            if (c.comboTempo <= 0.0f) c.comboSeq.clear();
        }
        c.desdeDano += dt;
        if (c.vivo) tickStatus(world, e, dt);  // [#94]
        if (!c.vivo) {
            c.tempoMorto += dt;
            const float espera = e.kind == EntityKind::Player ? g.tempoRenascer : g.tempoRenascerNpc;
            if (c.renasce && c.tempoMorto >= espera) respawn(world, e);  // [mobs] mob: o spawner repõe
            continue;
        }
        if (c.regenEquip > 0.0f && e.stats.vida < e.stats.vidaMax) {  // [inventario] regeneração de equipamento
            e.stats.vida = std::min(e.stats.vidaMax, e.stats.vida + c.regenEquip * dt);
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
