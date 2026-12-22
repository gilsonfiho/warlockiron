#include "fauna/FaunaSystem.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

const char* faunaStateName(FaunaState s) {
    switch (s) {
    case FaunaState::Pastando: return "pastando";
    case FaunaState::Vagando: return "vagando";
    case FaunaState::Alerta: return "alerta";
    case FaunaState::Fugindo: return "fugindo";
    case FaunaState::Aviso: return "aviso";
    case FaunaState::Atacando: return "atacando";
    case FaunaState::Voltando: return "voltando";
    case FaunaState::Domando: return "domando";
    }
    return "vagando";
}

namespace {
constexpr float kRaioChegada = 0.7f;
constexpr float kGiro = 5.0f;
constexpr float kOfertaExtra = 1.4f;  // m além do alcance da doma em que o prompt já aparece

Vec3 rodar(const Vec3& d, float ang) {
    const float c = std::cos(ang), s = std::sin(ang);
    return Vec3{d.x * c - d.z * s, 0.0f, d.x * s + d.z * c};
}
} // namespace

// ---------------------------------------------------------------------------
// Ciclo lunar
// ---------------------------------------------------------------------------

void FaunaSystem::setTime(float t) {
    tempo_ = std::max(0.0f, t);
    luaVista_ = -1;
}

int FaunaSystem::luaAtual() const {
    return fauna_ ? fauna_->ciclo().indiceEm(tempo_) : 0;
}

const LunarMoon* FaunaSystem::lua() const {
    if (!fauna_ || fauna_->ciclo().luas.empty()) return nullptr;
    return &fauna_->ciclo().luas[static_cast<size_t>(luaAtual())];
}

float FaunaSystem::restanteLua() const {
    return fauna_ ? fauna_->ciclo().restanteEm(tempo_) : 0.0f;
}

std::vector<FaunaLunarEvent> FaunaSystem::takeLunarEvents() {
    std::vector<FaunaLunarEvent> out;
    out.swap(eventosLua_);
    return out;
}

// ---------------------------------------------------------------------------
// População
// ---------------------------------------------------------------------------

void FaunaSystem::clear() {
    bichos_.clear();
    pendentes_.clear();
    eventosLua_.clear();
    eventosDoma_.clear();
    doma_ = TameState{};
    luaVista_ = -1;
}

bool FaunaSystem::habitatAtivo(const FaunaSpec& s, const FaunaHabitat& h) const {
    if (h.mundo != mundo_) return false;
    const LunarMoon* l = lua();
    return s.luas.empty() || (l && s.aparece(l->id));
}

EntityId FaunaSystem::spawn(World& world, NpcSystem& npcs, MobSystem& mobs, const FaunaSpec& spec, const Vec3& pos,
                            int habitat, int bando) {
    npcs_ = &npcs;
    mobsys_ = &mobs;
    if (!mobs_) return kInvalidEntity;
    const MobDef* def = mobs_->find(spec.id);
    if (!def) return kInvalidEntity;
    const EntityId id = mobs.spawnMob(world, npcs, *def, pos, -1);
    Entity* e = world.get(id);
    if (!e) return kInvalidEntity;
    e->multCorrida = spec.multCorrida;
    FaunaInstance f;
    f.entity = id;
    f.especie = spec.id;
    f.spec = &spec;
    f.habitat = habitat;
    f.bando = bando;
    f.origem = pos;
    f.estado = FaunaState::Pastando;
    f.espera = rng_.range(0.2f, 3.0f);  // não liga tudo junto
    bichos_.push_back(std::move(f));
    return id;
}

int FaunaSystem::trySpawnHabitat(World& world, NpcSystem& npcs, MobSystem& mobs, const FaunaSpec& s, int habitat,
                                 int quantidade) {
    if (!fauna_ || !escolherPonto_ || quantidade < 1) return 0;
    const FaunaHabitat& h = s.habitats[static_cast<size_t>(habitat)];
    const FaunaRules& g = fauna_->regras();
    const float distMin = h.distanciaMinJogador >= 0.0f ? h.distanciaMinJogador : g.distanciaMinJogador;
    const Entity* p = world.player();
    for (int t = 0; t < std::max(1, g.tentativasPonto); ++t) {
        const Vec3 pos = escolherPonto_(h.distrito, rng_);
        if (p && distanceXZ(pos, p->pos) < distMin) continue;
        if (temSeguro_ && distanceXZ(pos, seguro_) < distMin) continue;
        const int bando = quantidade > 1 ? proximoBando_++ : 0;
        int nasceram = 0;
        for (int i = 0; i < quantidade; ++i) {
            Vec3 q = pos;
            if (i > 0) {  // o resto da manada em volta do líder
                const float ang = rng_.range(0.0f, 2.0f * kPi);
                const float r = rng_.range(1.6f, 4.0f);
                q = pos + Vec3{std::cos(ang) * r, 0.0f, std::sin(ang) * r};
                if (dentro_ && !dentro_(q)) q = pos;
            }
            if (spawn(world, npcs, mobs, s, q, habitat, bando) != kInvalidEntity) {
                bichos_.back().origem = pos;  // a manada vagueia em torno do mesmo ponto
                ++nasceram;
            }
        }
        return nasceram;
    }
    return 0;
}

void FaunaSystem::fillHabitats(World& world, NpcSystem& npcs, MobSystem& mobs) {
    if (!fauna_) return;
    for (const FaunaSpec& s : fauna_->all()) {
        for (int h = 0; h < static_cast<int>(s.habitats.size()); ++h) {
            const FaunaHabitat& hab = s.habitats[static_cast<size_t>(h)];
            if (!habitatAtivo(s, hab)) continue;
            int falta = hab.max - countInHabitat(s.id, h) - pendingInHabitat(s.id, h);
            while (falta > 0) {
                const int bando = rng_.rangeInt(hab.bandoMin, hab.bandoMax);
                const int n = std::min(falta, bando);
                const int nasceu = trySpawnHabitat(world, npcs, mobs, s, h, n);
                if (nasceu <= 0) {
                    for (int i = 0; i < n; ++i) pendentes_.push_back({s.id, h, 2.0f});  // sem ponto bom agora
                    falta -= n;
                } else {
                    falta -= nasceu;
                }
            }
        }
    }
}

void FaunaSystem::populate(World& world, NpcSystem& npcs, MobSystem& mobs) {
    npcs_ = &npcs;
    mobsys_ = &mobs;
    luaVista_ = luaAtual();
    fillHabitats(world, npcs, mobs);
}

const FaunaInstance* FaunaSystem::find(EntityId id) const {
    for (const FaunaInstance& f : bichos_) {
        if (f.entity == id) return &f;
    }
    return nullptr;
}

FaunaInstance* FaunaSystem::find(EntityId id) {
    for (FaunaInstance& f : bichos_) {
        if (f.entity == id) return &f;
    }
    return nullptr;
}

int FaunaSystem::countInHabitat(const std::string& especie, int habitat) const {
    return static_cast<int>(std::count_if(bichos_.begin(), bichos_.end(), [&](const FaunaInstance& f) {
        return f.especie == especie && f.habitat == habitat;
    }));
}

int FaunaSystem::pendingInHabitat(const std::string& especie, int habitat) const {
    return static_cast<int>(std::count_if(pendentes_.begin(), pendentes_.end(), [&](const Pendente& p) {
        return p.especie == especie && p.habitat == habitat;
    }));
}

int FaunaSystem::count(const std::string& especie) const {
    return static_cast<int>(std::count_if(bichos_.begin(), bichos_.end(),
                                          [&](const FaunaInstance& f) { return f.especie == especie; }));
}

// ---------------------------------------------------------------------------
// Passo
// ---------------------------------------------------------------------------

void FaunaSystem::update(World& world, NpcSystem& npcs, MobSystem& mobs, float dt) {
    if (!fauna_ || !mobs_) return;
    npcs_ = &npcs;
    mobsys_ = &mobs;
    tempo_ += dt;
    const FaunaRules& g = fauna_->regras();

    // Quem sumiu do mundo (corpo removido pelo MobSystem) libera a vaga do habitat.
    for (size_t i = 0; i < bichos_.size();) {
        const FaunaInstance& f = bichos_[i];
        if (world.get(f.entity)) {
            ++i;
            continue;
        }
        if (doma_.ativa && doma_.alvo == f.entity) cancelTame();
        if (!f.dormindo && !f.sumirAoFim) {
            pendentes_.push_back({f.especie, f.habitat, f.spec->habitats[static_cast<size_t>(f.habitat)].respawn});
        }
        bichos_.erase(bichos_.begin() + static_cast<std::ptrdiff_t>(i));
    }

    // Troca de lua: quem não é desta lua vai dormir; quem é acorda.
    const int lua = luaAtual();
    if (luaVista_ != lua) {
        const int antes = luaVista_;
        luaVista_ = lua;
        if (antes >= 0) {
            const LunarCycle& c = fauna_->ciclo();
            const LunarMoon& nova = c.luas[static_cast<size_t>(lua)];
            const LunarMoon& velha = c.luas[static_cast<size_t>(antes)];
            FaunaLunarEvent ev;
            ev.lua = lua;
            for (const FaunaSpec& s : fauna_->all()) {
                if (!s.noturna()) continue;
                const bool agora = s.aparece(nova.id), antesVisivel = s.aparece(velha.id);
                if (agora && !antesVisivel) ev.acordam.push_back(s.id);
                if (!agora && antesVisivel) ev.dormem.push_back(s.id);
            }
            for (FaunaInstance& f : bichos_) {
                if (!f.spec->aparece(nova.id) && !f.dormindo) {
                    f.dormindo = true;
                    f.graca = g.graca;
                }
            }
            pendentes_.erase(std::remove_if(pendentes_.begin(), pendentes_.end(),
                                            [&](const Pendente& p) {
                                                const FaunaSpec* s = fauna_->find(p.especie);
                                                return !s || !s->aparece(nova.id);
                                            }),
                             pendentes_.end());
            eventosLua_.push_back(std::move(ev));
            fillHabitats(world, npcs, mobs);
        }
    }

    // Vagas: renascem num ponto do habitat longe do jogador.
    for (size_t i = 0; i < pendentes_.size();) {
        Pendente& p = pendentes_[i];
        p.tempo -= dt;
        if (p.tempo > 0.0f) {
            ++i;
            continue;
        }
        const FaunaSpec* s = fauna_->find(p.especie);
        if (!s || !habitatAtivo(*s, s->habitats[static_cast<size_t>(p.habitat)])) {
            pendentes_.erase(pendentes_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (trySpawnHabitat(world, npcs, mobs, *s, p.habitat, 1) > 0) {
            pendentes_.erase(pendentes_.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            p.tempo = 2.0f;
            ++i;
        }
    }

    // IA
    const Entity* player = world.player();
    for (size_t i = 0; i < bichos_.size(); ++i) {
        FaunaInstance& f = bichos_[i];
        Entity* e = world.get(f.entity);
        if (!e) continue;
        think(world, f, *e, player, dt);
    }
    updateTame(world, dt);

    // Quem dorme some quando o jogador não vê (longe) ou ao fim da graça.
    for (size_t i = 0; i < bichos_.size();) {
        FaunaInstance& f = bichos_[i];
        const Entity* e = world.get(f.entity);
        bool sumir = false;
        if (f.dormindo && e && !(doma_.ativa && doma_.alvo == f.entity)) {
            f.graca -= dt;
            const float d = player ? distanceXZ(e->pos, player->pos) : 1e9f;
            sumir = d > g.raioRecolher || f.graca <= 0.0f;
        }
        if (f.sumirAoFim && f.estado == FaunaState::Domando && f.tempo > 2.2f) sumir = true;
        if (sumir && e) {
            const bool repor = f.sumirAoFim;
            const std::string esp = f.especie;
            const int hab = f.habitat;
            mobs.despawn(world, npcs, f.entity);
            if (repor) {
                const FaunaSpec* s = fauna_->find(esp);
                if (s) pendentes_.push_back({esp, hab, s->habitats[static_cast<size_t>(hab)].respawn});
            }
            bichos_.erase(bichos_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

void FaunaSystem::stop(World& world, EntityId id) {
    world.setInput(id, MoveInput{});
}

void FaunaSystem::enter(FaunaInstance& f, FaunaState s) {
    f.estado = s;
    f.tempo = 0.0f;
    f.temAlvo = false;
    f.preso = 0.0f;
    if (s == FaunaState::Pastando) f.espera = rng_.range(f.spec->pastarMin, f.spec->pastarMax);
}

bool FaunaSystem::provocado(const Entity& e, const Entity* p, float memoria) const {
    return p && p->combate.vivo && e.combate.desdeDano < memoria && e.combate.ultimoAgressor == p->id;
}

bool FaunaSystem::hasLineOfSight(const World& world, const Entity& e, const Entity& p) const {
    const Vec3 olho{0.0f, 0.9f, 0.0f};
    return world.raycast(e.pos + olho, p.pos + olho) > 1.0f;
}

float FaunaSystem::fugaEfetiva(const World& world, const FaunaInstance& f) const {
    const Entity* p = world.player();
    float r = f.spec->fuga;
    if (!p) return r;
    if (p->correndo && p->velocidadeAtual > 4.0f) r *= f.spec->fugaCorrida;
    const FaunaTaming& d = f.spec->doma;
    if (d.ativa && f.recargaDoma <= 0.0f && itens_ && !d.isca.empty() && itens_(d.isca) >= d.iscaQtd &&
        !p->correndo && p->velocidadeAtual <= d.velocidadeMax * 1.6f && !p->montaria.ativa()) {
        r = std::min(r, d.fugaComIsca);  // a isca amansa quem chega devagar
    }
    return r;
}

void FaunaSystem::alarm(World& world, const FaunaInstance& origem) {
    if (origem.bando == 0) return;
    const Entity* o = world.get(origem.entity);
    const Entity* p = world.player();
    if (!o) return;
    for (FaunaInstance& f : bichos_) {
        if (f.entity == origem.entity || f.bando != origem.bando) continue;
        const Entity* e = world.get(f.entity);
        if (!e || !e->combate.vivo || distanceXZ(e->pos, o->pos) > 24.0f) continue;
        if (f.estado == FaunaState::Domando) continue;
        if (f.spec->comportamento == FaunaBehavior::Pacifico) {
            if (f.estado != FaunaState::Fugindo) {
                enter(f, FaunaState::Fugindo);
                f.fugaAte = 3.0f;
            }
        } else if (p && p->combate.vivo && f.estado != FaunaState::Atacando) {
            enter(f, FaunaState::Atacando);  // a manada defende quem foi ferido
        }
    }
}

bool FaunaSystem::moveTo(World& world, FaunaInstance& f, Entity& e, const Vec3& alvo, bool correr, float dt) {
    Vec3 d = alvo - e.pos;
    d.y = 0.0f;
    const float dist = lengthXZ(d);
    if (dist <= kRaioChegada) {
        stop(world, e.id);
        return true;
    }
    const MobDef* def = mobs_ ? mobs_->find(f.especie) : nullptr;
    const float ritmo = correr ? 1.0f : std::min(def ? def->ritmo : 0.5f, std::max(0.25f, dist / 1.5f));
    MoveInput in;
    in.direcao = normalizeXZ(d) * ritmo;
    in.correr = correr;
    world.setInput(e.id, in);
    if (e.velocidadeAtual < 0.25f) f.preso += dt;
    else f.preso = 0.0f;
    return f.preso > 1.4f;  // preso numa parede: conta como chegada para escolher outro ponto
}

Vec3 FaunaSystem::fleeDirection(const World& world, const Entity& e, const Vec3& de, FaunaInstance& f) {
    Vec3 base = normalizeXZ(e.pos - de);
    if (lengthXZ(base) < 0.01f) base = directionFromYaw(e.yaw);
    static const float kAngulos[] = {0.0f, 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f, 2.3f, -2.3f};
    const float lado = (f.travadas % 2 == 0) ? 1.0f : -1.0f;  // a cada trava, tenta o outro lado primeiro
    const Vec3 olho{0.0f, 0.6f, 0.0f};
    Vec3 melhor = base;
    for (float a : kAngulos) {
        const Vec3 dir = rodar(base, a * lado);
        const Vec3 fim = e.pos + dir * 5.0f;
        if (dentro_ && !dentro_(fim)) continue;
        if (world.raycast(e.pos + olho, fim + olho) > 1.0f) return dir;
    }
    return melhor;
}

void FaunaSystem::think(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dt) {
    const FaunaSpec& s = *f.spec;
    f.tempo += dt;
    f.recargaDoma = std::max(0.0f, f.recargaDoma - dt);
    f.fugaAte = std::max(0.0f, f.fugaAte - dt);

    // Voo: decola ao fugir, pousa quando acalma (só visual: a física segue no chão).
    const float alvoVoo = (s.voa && f.estado == FaunaState::Fugindo) ? s.alturaVoo : 0.0f;
    const float passoVoo = (alvoVoo > e.alturaVoo ? 5.0f : 3.0f) * dt;
    e.alturaVoo += std::clamp(alvoVoo - e.alturaVoo, -passoVoo, passoVoo);
    e.pastando = f.estado == FaunaState::Pastando && f.espera > 0.0f && !f.sumirAoFim;

    if (!e.combate.vivo) {
        e.pastando = false;
        e.alturaVoo = 0.0f;
        stop(world, e.id);
        return;
    }
    const bool jogadorVivo = p && p->combate.vivo;
    const float dist = jogadorVivo ? distanceXZ(e.pos, p->pos) : 1e9f;
    if (dist > fauna_->regras().raioAtivo && f.estado != FaunaState::Domando) {
        stop(world, e.id);  // longe demais para valer a IA
        return;
    }

    if (f.estado == FaunaState::Domando) {
        stop(world, e.id);
        e.pastando = false;
        if (jogadorVivo && !f.sumirAoFim) turnTowards(e, yawFromDirection(p->pos - e.pos), kGiro, dt);
        return;
    }

    switch (f.estado) {
    case FaunaState::Fugindo:
        thinkFlee(world, f, e, p, dist, dt);
        break;
    case FaunaState::Atacando:
    case FaunaState::Voltando:
        thinkFight(world, f, e, p, dist, dt);
        break;
    default:
        thinkCalm(world, f, e, p, dist, dt);
        break;
    }
}

void FaunaSystem::thinkCalm(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt) {
    const FaunaSpec& s = *f.spec;
    const bool jogadorVivo = p && p->combate.vivo;

    if (jogadorVivo && provocado(e, p, s.memoria)) {
        if (s.comportamento == FaunaBehavior::Pacifico) {
            enter(f, FaunaState::Fugindo);
            f.fugaAte = 8.0f;
        } else {
            enter(f, FaunaState::Atacando);
        }
        alarm(world, f);
        return;
    }
    if (jogadorVivo && s.comportamento == FaunaBehavior::Pacifico) {
        if (dist < fugaEfetiva(world, f)) {
            enter(f, FaunaState::Fugindo);
            f.fugaAte = 1.5f;
            alarm(world, f);
            return;
        }
    } else if (jogadorVivo && s.comportamento == FaunaBehavior::Territorial) {
        const float noNinho = distanceXZ(p->pos, f.origem);
        if (noNinho < s.territorio && hasLineOfSight(world, e, *p)) {
            if (f.estado != FaunaState::Aviso) enter(f, FaunaState::Aviso);
        } else if (f.estado == FaunaState::Aviso && noNinho > s.territorio * 1.4f) {
            enter(f, FaunaState::Vagando);
        }
    } else if (jogadorVivo && s.comportamento == FaunaBehavior::Hostil) {
        if (dist < s.alerta && hasLineOfSight(world, e, *p)) {
            enter(f, FaunaState::Atacando);
            return;
        }
    }

    // Alerta: levanta a cabeça e vigia quem chegou perto (sem fugir nem atacar).
    if (jogadorVivo && f.estado != FaunaState::Aviso && dist < s.alerta) {
        if (f.estado != FaunaState::Alerta) enter(f, FaunaState::Alerta);
    } else if (f.estado == FaunaState::Alerta && (!jogadorVivo || dist > s.alerta * 1.2f) && f.tempo > 1.5f) {
        enter(f, FaunaState::Vagando);
    }

    switch (f.estado) {
    case FaunaState::Alerta:
        stop(world, e.id);
        if (jogadorVivo) turnTowards(e, yawFromDirection(p->pos - e.pos), kGiro, dt);
        break;
    case FaunaState::Aviso:
        stop(world, e.id);
        if (jogadorVivo) turnTowards(e, yawFromDirection(p->pos - e.pos), kGiro * 1.4f, dt);
        if (f.tempo >= s.aviso) enter(f, FaunaState::Atacando);
        break;
    case FaunaState::Pastando:
        stop(world, e.id);
        f.espera -= dt;
        if (f.espera <= 0.0f) {
            enter(f, FaunaState::Vagando);
        } else if (f.tempo > 0.0f && f.tempo < 0.0001f) {
            // (entrada no estado)
        }
        break;
    case FaunaState::Vagando:
    default: {
        if (!f.temAlvo) {
            const MobDef* def = mobs_->find(f.especie);
            const float raio = std::max(2.0f, def ? def->raioVagar : 8.0f);
            Vec3 escolhido = f.origem;
            const Vec3 olho{0.0f, 0.6f, 0.0f};
            for (int t = 0; t < 8; ++t) {
                const float ang = rng_.range(0.0f, 2.0f * kPi);
                const float r = raio * std::sqrt(rng_.nextFloat());
                const Vec3 q = f.origem + Vec3{std::cos(ang) * r, 0.0f, std::sin(ang) * r};
                if (dentro_ && !dentro_(q)) continue;
                escolhido = q;
                if (world.raycast(e.pos + olho, q + olho) > 1.0f) break;
            }
            f.alvo = escolhido;
            f.temAlvo = true;
            f.preso = 0.0f;
        }
        if (moveTo(world, f, e, f.alvo, false, dt)) {
            // Chegou: pasta (com a chance da espécie) ou só espera um pouco.
            enter(f, FaunaState::Pastando);
            if (!rng_.chance(s.pastar)) f.espera = rng_.range(1.0f, 3.0f);
        }
        break;
    }
    }
}

void FaunaSystem::thinkFlee(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt) {
    const FaunaSpec& s = *f.spec;
    const bool jogadorVivo = p && p->combate.vivo;
    if (!jogadorVivo) {
        enter(f, FaunaState::Vagando);
        return;
    }
    const float fim = std::max(8.0f, s.fuga * s.fugaFim);
    if (dist > fim && f.fugaAte <= 0.0f && f.tempo > 1.2f) {
        enter(f, FaunaState::Alerta);  // longe o bastante: para e vigia
        stop(world, e.id);
        return;
    }
    // Encurralado (bateu na parede várias vezes): neutro e territorial reagem; pacífico se encolhe.
    if (f.preso > 0.9f) {
        f.travadas++;
        f.preso = 0.0f;
        if (f.travadas >= 4 && dist < 3.5f && s.comportamento != FaunaBehavior::Pacifico) {
            f.travadas = 0;
            enter(f, FaunaState::Atacando);
            return;
        }
    }
    if (f.travadas >= 6) {
        f.travadas = 0;
        enter(f, FaunaState::Alerta);
        stop(world, e.id);
        return;
    }
    const Vec3 dir = fleeDirection(world, e, p->pos, f);
    MoveInput in;
    in.direcao = dir;
    in.correr = true;
    world.setInput(e.id, in);
    if (e.velocidadeAtual < 0.3f && f.tempo > 0.4f) f.preso += dt;
    else f.preso = 0.0f;
}

void FaunaSystem::thinkFight(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt) {
    const FaunaSpec& s = *f.spec;
    const bool jogadorVivo = p && p->combate.vivo;
    const float distCasa = distanceXZ(e.pos, f.origem);

    if (f.estado == FaunaState::Atacando) {
        const bool lembra = jogadorVivo && provocado(e, p, s.memoria);
        const bool territorial = s.comportamento == FaunaBehavior::Territorial &&
                                 jogadorVivo && distanceXZ(p->pos, f.origem) < s.territorio * 1.5f;
        const bool hostil = s.comportamento == FaunaBehavior::Hostil && jogadorVivo && dist < s.alerta * 1.4f;
        if (!jogadorVivo || dist > s.perseguir || distCasa > s.perseguir * 1.6f || !(lembra || territorial || hostil || f.tempo < 1.0f)) {
            enter(f, FaunaState::Voltando);
            return;
        }
        const WeaponDef& w = combat_ ? combat_->weaponFor(world, e) : WeaponDef{};
        const float folga = dist - e.raio - p->raio;
        const float alvoYaw = yawFromDirection(p->pos - e.pos);
        if (!combat_ || folga > w.alcance * 0.8f) {
            MoveInput in;
            in.direcao = normalizeXZ(p->pos - e.pos);
            in.correr = true;
            world.setInput(e.id, in);
        } else {
            stop(world, e.id);
            turnTowards(e, alvoYaw, kGiro, dt);
            if (std::fabs(angleDelta(e.yaw, alvoYaw)) < w.angulo * 0.5f * kPi / 180.0f) combat_->attack(world, e.id);
        }
        return;
    }

    // Voltando
    if (jogadorVivo && s.comportamento != FaunaBehavior::Pacifico && provocado(e, p, 1.0f)) {
        enter(f, FaunaState::Atacando);
        return;
    }
    if (moveTo(world, f, e, f.origem, false, dt)) {
        const FaunaRules& g = fauna_->regras();
        e.stats.vida = std::min(e.stats.vidaMax, e.stats.vida + (e.stats.vidaMax - e.stats.vida) * g.cura);
        enter(f, FaunaState::Pastando);
    }
}

// ---------------------------------------------------------------------------
// Doma
// ---------------------------------------------------------------------------

EntityId FaunaSystem::tameTarget(const World& world) const {
    const Entity* p = world.player();
    if (!p || !p->combate.vivo) return kInvalidEntity;
    EntityId melhor = kInvalidEntity;
    float melhorDist = 1e9f;
    for (const FaunaInstance& f : bichos_) {
        if (!f.spec->doma.ativa || f.dormindo || f.sumirAoFim) continue;
        const Entity* e = world.get(f.entity);
        if (!e || !e->combate.vivo) continue;
        const float borda = distanceXZ(e->pos, p->pos) - e->raio - p->raio;
        if (borda > f.spec->doma.alcance + kOfertaExtra || borda >= melhorDist) continue;
        melhor = f.entity;
        melhorDist = borda;
    }
    return melhor;
}

TameReason FaunaSystem::canTame(const World& world, EntityId alvo, int nivelJogador) const {
    const FaunaInstance* f = find(alvo);
    const Entity* e = world.get(alvo);
    const Entity* p = world.player();
    if (!f || !f->spec->doma.ativa || !p) return TameReason::NaoDomavel;
    if (!e || !e->combate.vivo || f->sumirAoFim) return TameReason::Morto;
    const FaunaTaming& d = f->spec->doma;
    if (nivelJogador < d.nivelMin) return TameReason::NivelBaixo;
    if (!d.isca.empty() && d.iscaQtd > 0 && (!itens_ || itens_(d.isca) < d.iscaQtd)) return TameReason::SemIsca;
    if (f->recargaDoma > 0.0f) return TameReason::Esperando;
    const float borda = distanceXZ(e->pos, p->pos) - e->raio - p->raio;
    if (borda > d.alcance + kOfertaExtra) return TameReason::Longe;
    return TameReason::Ok;
}

bool FaunaSystem::startTame(World& world, EntityId alvo, int nivelJogador) {
    if (doma_.ativa || canTame(world, alvo, nivelJogador) != TameReason::Ok) return false;
    FaunaInstance* f = find(alvo);
    const Entity* p = world.player();
    if (!f || !p) return false;
    doma_ = TameState{};
    doma_.ativa = true;
    doma_.alvo = alvo;
    doma_.golpesNoInicio = p->combate.golpes;
    enter(*f, FaunaState::Domando);
    TameEvent ev;
    ev.tipo = TameEventType::Iniciou;
    ev.alvo = alvo;
    ev.especie = f->especie;
    ev.montaria = f->spec->doma.montaria;
    if (const Entity* e = world.get(alvo)) ev.pos = e->pos;
    eventosDoma_.push_back(std::move(ev));
    return true;
}

void FaunaSystem::cancelTame() {
    if (!doma_.ativa) return;
    FaunaInstance* f = find(doma_.alvo);
    if (f && f->estado == FaunaState::Domando && !f->sumirAoFim) enter(*f, FaunaState::Alerta);
    doma_ = TameState{};
}

std::vector<TameEvent> FaunaSystem::takeTameEvents() {
    std::vector<TameEvent> out;
    out.swap(eventosDoma_);
    return out;
}

void FaunaSystem::updateTame(World& world, float dt) {
    if (!doma_.ativa) return;
    FaunaInstance* f = find(doma_.alvo);
    const Entity* e = world.get(doma_.alvo);
    const Entity* p = world.player();
    auto falhar = [&](TameFail motivo) {
        TameEvent ev;
        ev.tipo = TameEventType::Falhou;
        ev.alvo = doma_.alvo;
        ev.motivo = motivo;
        if (f) {
            ev.especie = f->especie;
            ev.montaria = f->spec->doma.montaria;
            f->recargaDoma = f->spec->doma.recarga;
            if (motivo != TameFail::Perdeu && f->estado == FaunaState::Domando) {
                enter(*f, FaunaState::Fugindo);  // o susto: foge
                f->fugaAte = 5.0f;
            }
        }
        if (e) ev.pos = e->pos;
        eventosDoma_.push_back(std::move(ev));
        doma_ = TameState{};
    };
    if (!f || !e || !e->combate.vivo || !p || !p->combate.vivo) {
        falhar(TameFail::Perdeu);
        return;
    }
    const FaunaTaming& d = f->spec->doma;
    if (p->combate.golpes != doma_.golpesNoInicio) {  // bateu em alguém: a confiança acaba
        falhar(TameFail::Atacou);
        return;
    }
    const float borda = distanceXZ(e->pos, p->pos) - e->raio - p->raio;
    if (borda > d.alcance * 2.5f) {
        falhar(TameFail::Longe);
        return;
    }
    doma_.calmo = borda <= d.alcance && p->velocidadeAtual <= d.velocidadeMax && !p->montaria.ativa();
    if (doma_.calmo) {
        doma_.progresso = std::min(1.0f, doma_.progresso + dt / d.tempo);
        doma_.fora = 0.0f;
    } else {
        doma_.progresso = std::max(0.0f, doma_.progresso - d.recuo * dt);
        doma_.fora += dt;
        if (doma_.fora >= d.tolerancia) {
            falhar(TameFail::Assustou);
            return;
        }
    }
    if (doma_.progresso >= 1.0f) {
        TameEvent ev;
        ev.tipo = TameEventType::Sucesso;
        ev.alvo = doma_.alvo;
        ev.especie = f->especie;
        ev.montaria = d.montaria;
        ev.isca = d.isca;
        ev.iscaQtd = d.iscaQtd;
        ev.pos = e->pos;
        eventosDoma_.push_back(std::move(ev));
        f->sumirAoFim = true;  // a criatura se junta ao jogador e some do mundo
        f->tempo = 0.0f;
        doma_ = TameState{};
    }
}

} // namespace warlock
