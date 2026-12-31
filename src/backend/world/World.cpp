#include "world/World.hpp"

#include <algorithm>
#include <cmath>

#include "world/Collision.hpp"

namespace warlock {
namespace {

bool circleOverBox(const Vec3& p, float r, const AABB& b) {
    const float dx = p.x - clampf(p.x, b.min.x, b.max.x);
    const float dz = p.z - clampf(p.z, b.min.z, b.max.z);
    return dx * dx + dz * dz < r * r;
}

bool circleOverSupport(const Vec3& p, float r, const Apoio& a) {
    const Vec3 d{p.x - a.centro.x, 0.0f, p.z - a.centro.z};
    const Vec3 f = directionFromYaw(a.yaw);
    const float frente = std::max(0.0f, std::fabs(dot(d, f)) - a.meioComprimento);
    const float lado = std::max(0.0f, std::fabs(d.x * -f.z + d.z * f.x) - a.meiaLargura);
    return frente * frente + lado * lado < r * r;
}

} // namespace

World::World(uint64_t seed) : seed_(seed), rng_(seed) {}

void World::reset(uint64_t seed) {
    seed_ = seed;
    rng_.reseed(seed);
    tempo_ = 0.0;
    nextId_ = 1;
    playerId_ = kInvalidEntity;
    entities_.clear();
    colliders_.clear();
    pisos_.clear();
    apoios_.clear();
    salas_.clear();
    hasBounds_ = false;
}

EntityId World::spawn(Entity e) {
    e.id = nextId_++;
    entities_.push_back(std::move(e));
    return entities_.back().id;
}

EntityId World::spawnCharacter(const std::string& nome, const std::string& racaId,
                               EntityKind kind, const Vec3& pos, float yaw,
                               const std::string& faccaoId, const std::string& classeId) {
    Entity e;
    e.kind = kind;
    e.nome = nome;
    e.racaId = racaId;
    e.pos = pos;
    e.yaw = yaw;
    e.faccaoId = faccaoId;
    const RaceDef* race = data_ ? data_->racas.find(racaId) : nullptr;
    if (race) {
        if (kind == EntityKind::Player) {  // [classes]
            const ClassDef* c = data_->classes.findFor(racaId, classeId);
            e.classeEscolhida = c != nullptr;
            if (!c) c = data_->classes.defaultFor(racaId);
            if (c) e.classeId = c->id;
        }
        const DerivedStats s = computeStats(*race, classTraits(data_->classes, e), e.progresso, data_->progressao);
        e.altura = race->corpo.altura;
        e.escala = race->corpo.altura / 1.8f;
        e.raio = s.raio;
        e.velocidade = s.velocidade;
        e.forcaPulo = s.forcaPulo;
        e.stats.vidaMax = e.stats.vida = s.vidaMax;
        e.stats.energiaMax = e.stats.energia = s.energiaMax;
        if (e.faccaoId.empty()) e.faccaoId = race->faccaoPadrao;
    }
    const EntityId id = spawn(std::move(e));
    if (kind == EntityKind::Player) playerId_ = id;
    return id;
}

bool World::remove(EntityId id) {
    const auto it = std::find_if(entities_.begin(), entities_.end(),
                                 [id](const Entity& e) { return e.id == id; });
    if (it == entities_.end()) return false;
    entities_.erase(it);
    if (id == playerId_) playerId_ = kInvalidEntity;
    return true;
}

Entity* World::get(EntityId id) {
    for (auto& e : entities_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

const Entity* World::get(EntityId id) const {
    for (const auto& e : entities_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

float World::raycast(const Vec3& from, const Vec3& to) const {
    float best = 2.0f;
    for (const auto& c : colliders_) best = std::min(best, segmentAABB(from, to, c));
    return best;
}

void World::setInput(EntityId id, const MoveInput& input) {
    if (Entity* e = get(id)) {
        if (!e->combate.vivo) {  // [combate] morto não se mexe
            e->input = MoveInput{};
            return;
        }
        const bool pular = e->input.pular || input.pular;  // não perde o pulo entre passos
        e->input = input;
        e->input.pular = pular;
    }
}

void World::update(float dt) {
    tempo_ += dt;
    anteriores_.clear();
    for (const auto& e : entities_) anteriores_.push_back(e.pos);
    for (auto& e : entities_) stepEntity(e, dt);
    separatePlayersFromMobs(dt);
}

bool World::solidFor(const Entity& jogador, const Entity& npc) const {
    if (npc.kind != EntityKind::Npc || !npc.combate.vivo) return false;
    if (!npc.mobId.empty()) return true;
    return data_ && data_->faccoes.attitude(npc.faccaoId, jogador.faccaoId) == Attitude::Hostil;
}

// [#127] Jogador e mob não ocupam o mesmo lugar. Quem avançou sobre o outro é
// quem para; o jogador ainda empurra o mob devagar, para não ficar cercado sem
// saída. Se já começaram sobrepostos (nascer, cair em cima, desmontar), os dois
// se afastam aos poucos em vez de saltar.
void World::separatePlayersFromMobs(float dt) {
    constexpr float kAfastar = 4.0f;    // m/s para desfazer uma sobreposição antiga
    constexpr float kEmpurrar = 0.6f;   // m/s que o mob cede ao jogador que insiste
    for (size_t i = 0; i < entities_.size(); ++i) {
        Entity& a = entities_[i];
        if (a.kind != EntityKind::Player || !a.combate.vivo || a.pilotando) continue;
        for (size_t j = 0; j < entities_.size(); ++j) {
            Entity& b = entities_[j];
            const float alcance = a.raio + b.raio;
            const Vec3 d{a.pos.x - b.pos.x, 0.0f, a.pos.z - b.pos.z};
            const float dist = lengthXZ(d);
            if (dist >= alcance || !solidFor(a, b)) continue;
            // Só vale na mesma altura: dá para passar por cima voando.
            const float base = b.pos.y + b.alturaVoo;
            if (a.pos.y >= base + b.altura || a.pos.y + a.altura <= base) continue;

            // Normal do mob para o jogador. Um passo longo pode ter cruzado o
            // centro: aí vale o lado em que o jogador estava antes.
            const Vec3 antes{anteriores_[i].x - anteriores_[j].x, 0.0f, anteriores_[i].z - anteriores_[j].z};
            const float distAntes = lengthXZ(antes);
            Vec3 n = dist > 1e-4f ? d / dist : directionFromYaw(a.yaw) * -1.0f;
            float lado = dist;  // posição do jogador ao longo de n
            if (distAntes > 1e-4f && dot(d, antes) < 0.0f) {
                n = antes / distAntes;
                lado = dot(d, n);
            }
            const float sobra = alcance - lado;

            const float avancoA = std::max(0.0f, -dot(a.pos - anteriores_[i], n));
            const float avancoB = std::max(0.0f, dot(b.pos - anteriores_[j], n));
            const float avanco = avancoA + avancoB;
            const float nova = std::min(sobra, avanco);
            const float antiga = std::min(sobra - nova, kAfastar * dt) * 0.5f;
            const float doJogador = avanco > 0.0f ? nova * avancoA / avanco : 0.0f;
            const float peso = std::min(1.0f, a.raio * a.raio / std::max(1e-4f, b.raio * b.raio));
            const float cede = std::min(doJogador, kEmpurrar * peso * dt);
            a.pos += n * (doJogador - cede + antiga);
            b.pos += n * -(nova - doJogador + cede + antiga);

            // Tira a velocidade que leva um para dentro do outro (desliza de lado).
            const float va = a.vel.x * n.x + a.vel.z * n.z;
            if (va < 0.0f) {
                a.vel.x -= n.x * va;
                a.vel.z -= n.z * va;
                a.velocidadeAtual = lengthXZ(a.vel);
            }
            const float vb = b.vel.x * n.x + b.vel.z * n.z;
            if (vb > 0.0f) {
                b.vel.x -= n.x * vb;
                b.vel.z -= n.z * vb;
                b.velocidadeAtual = lengthXZ(b.vel);
            }
            resolveCollisions(a);  // o empurrão não atravessa parede
            resolveCollisions(b);
        }
    }
}

void World::stepEntity(Entity& e, float dt) {
    const PhysicsConfig& p = physics_;
    if (e.pilotando) {  // [pilotar] a posição vem do veículo/montaria
        e.vel = Vec3{};
        e.velocidadeAtual = 0.0f;
        e.noChao = true;
        e.agachado = false;
        return;
    }
    // [montarias] montado: movimento da montaria; morto cai da sela
    if (e.montaria.ativa()) {
        const MountDef* m = data_ ? data_->montarias.find(e.montaria.id) : nullptr;
        if (!m || !e.combate.vivo) {
            dismount(*this, e, true);
        } else {
            e.agachado = false;
            stepMounted(e, *m, dt);
            return;
        }
    }

    // Direção desejada (limitada a módulo 1)
    Vec3 dir{e.input.direcao.x, 0.0f, e.input.direcao.z};
    float mag = lengthXZ(dir);
    if (mag > 1.0f) dir = dir / mag;
    // [combate] morto fica no chão; durante o golpe o corpo quase para.
    if (!e.combate.vivo) {
        dir = Vec3{};
        mag = 0.0f;
        e.input.pular = false;
    } else if (e.combate.travaGolpe > 0.0f) {
        dir = dir * (data_ ? data_->combate.regras.movimentoNoGolpe : 0.3f);
        e.input.pular = false;
    }
    const bool querMover = mag > 0.05f;

    // [#168] Ctrl no chão agacha: anda devagar e não corre. Pular levanta.
    e.agachado = e.input.descer && e.noChao && !e.input.pular && e.combate.vivo;

    // Corrida gasta energia; sem energia, volta a andar.
    const bool podeCorrer = e.stats.energia > p.energiaMinimaCorrida;
    e.correndo = e.input.correr && querMover && podeCorrer && !e.agachado && e.combate.faltaSoltar <= 0.0f;  // [#124] mirando, só anda
    if (e.correndo) {
        e.stats.energia = std::max(0.0f, e.stats.energia - p.custoEnergiaCorrida * dt);
    } else {
        e.stats.energia = std::min(e.stats.energiaMax, e.stats.energia + p.regenEnergia * dt);
    }

    const float vMax = e.velocidade * (e.correndo ? e.multCorrida : e.agachado ? p.fatorAgachado : 1.0f) *
                       e.combate.multVelocidade;  // [habilidades]
    const Vec3 alvo = dir * vMax;
    Vec3 horiz{e.vel.x, 0.0f, e.vel.z};
    // No chão, frear (alvo mais lento que a velocidade atual) usa a desaceleração.
    const bool freando = lengthXZ(alvo) < lengthXZ(horiz);
    const float accChao = freando ? p.desaceleracaoChao : p.aceleracaoChao;
    const float acc = (e.noChao ? accChao : p.aceleracaoAr) * dt;
    const Vec3 diff = alvo - horiz;
    const float dl = lengthXZ(diff);
    horiz = dl <= acc ? alvo : horiz + diff * (acc / dl);
    e.vel.x = horiz.x;
    e.vel.z = horiz.z;

    // Pulo e gravidade
    if (e.input.pular && e.noChao) {
        e.vel.y = e.forcaPulo;
        e.noChao = false;
    }
    e.input.pular = false;
    e.vel.y += p.gravidade * dt;

    const float yAntes = e.pos.y;
    e.pos += e.vel * dt;
    landOnGround(e, dt, yAntes);  // antes das paredes: quem caiu em cima não é empurrado
    resolveCollisions(e);
    if (querMover && !e.noChao && e.kind == EntityKind::Player) climbLedge(e, normalizeXZ(dir));

    // Vira o corpo na direção do movimento (o golpe e a corda puxada mantêm a mira)
    if (querMover && e.combate.travaGolpe <= 0.0f && e.combate.faltaSoltar <= 0.0f) {
        const float alvoYaw = yawFromDirection(dir);
        const float d = angleDelta(e.yaw, alvoYaw);
        const float passo = p.velocidadeGiro * dt;
        e.yaw += std::fabs(d) <= passo ? d : (d > 0 ? passo : -passo);
    }
    e.velocidadeAtual = lengthXZ(e.vel);
}

float World::supportHeight(const Vec3& p, float raio, float pe) const {
    constexpr float kFolga = 0.05f;
    const float r = raio * 0.5f;  // metade do corpo precisa estar em cima
    float h = groundHeight(p);
    for (const AABB& c : colliders_) {
        if (c.max.y > h && c.max.y <= pe + kFolga && circleOverBox(p, r, c)) h = c.max.y;
    }
    for (const Apoio& a : apoios_) {
        if (a.topo > h && a.topo <= pe + kFolga && circleOverSupport(p, r, a)) h = a.topo;
    }
    return h;
}

void World::climbLedge(Entity& e, const Vec3& dir) const {
    constexpr float kAlcance = 0.7f;  // quanto acima dos pés ainda dá para agarrar
    constexpr float kSobra = 0.25f;   // passa um pouco do topo para avançar sobre ele
    const Vec3 frente = e.pos + dir * 0.2f;
    float topo = -1.0f;
    for (const AABB& c : colliders_) {
        if (c.max.y > e.pos.y && c.max.y <= e.pos.y + kAlcance && circleOverBox(frente, e.raio, c)) {
            topo = std::max(topo, c.max.y);
        }
    }
    for (const Apoio& a : apoios_) {
        if (a.topo > e.pos.y && a.topo <= e.pos.y + kAlcance && circleOverSupport(frente, e.raio, a)) {
            topo = std::max(topo, a.topo);
        }
    }
    if (topo < 0.0f) return;
    e.vel.y = std::max(e.vel.y, std::sqrt(-2.0f * physics_.gravidade * (topo - e.pos.y + kSobra)));
}

float World::groundHeight(const Vec3& p) const {
    float h = 0.0f;
    for (const AABB& piso : pisos_) {
        if (piso.containsXZ(p)) h = std::max(h, piso.max.y);
    }
    return h;
}

// [#59] Calçadas são pisos elevados: abaixo do piso a entidade sobe o
// meio-fio; ao sair dele, desce colada ao chão em vez de cair como num pulo.
void World::landOnGround(Entity& e, float dt, float yAntes) {
    constexpr float kDegrauDescida = 0.35f;
    const float chao = supportHeight(e.pos, e.raio, yAntes);
    const bool estavaNoChao = e.noChao;
    if (e.pos.y <= chao || (estavaNoChao && e.vel.y <= 0.0f && e.pos.y - chao <= kDegrauDescida)) {
        e.pos.y = chao;
        if (e.vel.y < 0.0f) e.vel.y = 0.0f;
        e.noChao = true;
        e.tempoNoAr = 0.0f;
    } else {
        e.noChao = false;
        e.tempoNoAr += dt;
    }
}

// [montarias] Terrestre: anda e corre na velocidade da montaria, sem gastar
// energia, e pula. Voadora: Espaço sobe (decola do chão), Ctrl desce, solto
// fica pairando; no ar vale a velocidade de voo e não há gravidade.
void World::stepMounted(Entity& e, const MountDef& m, float dt) {
    const PhysicsConfig& p = physics_;
    Vec3 dir{e.input.direcao.x, 0.0f, e.input.direcao.z};
    const float mag = lengthXZ(dir);
    if (mag > 1.0f) dir = dir / mag;
    const bool querMover = mag > 0.05f;
    e.stats.energia = std::min(e.stats.energiaMax, e.stats.energia + p.regenEnergia * dt);

    const bool noAr = m.voa && e.pos.y > supportHeight(e.pos, e.raio, e.pos.y) + m.pairar + 0.05f;
    e.correndo = e.input.correr && querMover;
    const float base = noAr ? m.velocidadeVoo : m.velocidade;
    const float vMax = base * (e.correndo ? m.multCorrida : 1.0f) * e.combate.multVelocidade;
    const Vec3 alvo = dir * vMax;
    Vec3 horiz{e.vel.x, 0.0f, e.vel.z};
    const Vec3 diff = alvo - horiz;
    const float dl = lengthXZ(diff);
    const float freio = lengthXZ(alvo) < lengthXZ(horiz) ? 1.6f : 1.0f;
    const float acc = m.aceleracao * freio * (noAr || e.noChao || m.voa ? 1.0f : 0.4f) * dt;
    horiz = dl <= acc ? alvo : horiz + diff * (acc / dl);
    e.vel.x = horiz.x;
    e.vel.z = horiz.z;

    if (m.voa) {
        float vy = 0.0f;
        if (e.input.subir || e.input.pular) vy = m.subida;
        else if (e.input.descer) vy = -m.subida;
        e.vel.y += (vy - e.vel.y) * std::min(1.0f, 6.0f * dt);
        e.input.pular = false;
        const float yAntes = e.pos.y;
        e.pos += e.vel * dt;
        if (e.pos.y > m.altitudeMax) {
            e.pos.y = m.altitudeMax;
            e.vel.y = std::min(e.vel.y, 0.0f);
        }
        const float pairar = supportHeight(e.pos, e.raio, yAntes) + m.pairar;
        // Quem galopa desce o degrau da calçada em vez de sair voando (só com marchas: o dragão não muda).
        const bool degrau = !m.marchas.empty() && !e.montaria.voando && vy <= 0.0f && e.pos.y - pairar < 0.35f;
        if (e.pos.y <= pairar || degrau) {
            e.pos.y = pairar;
            if (e.vel.y < 0.0f) e.vel.y = 0.0f;
        }
        e.montaria.voando = e.pos.y > pairar + 0.05f;
        e.noChao = !e.montaria.voando;
        e.tempoNoAr = e.noChao ? 0.0f : e.tempoNoAr + dt;
    } else {
        if (e.input.pular && e.noChao) {
            e.vel.y = m.pulo;
            e.noChao = false;
        }
        e.input.pular = false;
        e.vel.y += p.gravidade * dt;
        const float yAntes = e.pos.y;
        e.pos += e.vel * dt;
        landOnGround(e, dt, yAntes);
        resolveCollisions(e);
    }
    if (m.voa) resolveCollisions(e);

    if (querMover) {
        const float alvoYaw = yawFromDirection(dir);
        const float d = angleDelta(e.yaw, alvoYaw);
        const float passo = p.velocidadeGiro * 0.45f * dt;  // montaria vira mais devagar
        e.yaw += std::fabs(d) <= passo ? d : (d > 0 ? passo : -passo);
    }
    e.velocidadeAtual = lengthXZ(e.vel);
}

void World::resolveCollisions(Entity& e) {
    for (const auto& c : colliders_) {
        // Só colide se o corpo estiver na faixa de altura da caixa.
        if (e.pos.y >= c.max.y || e.pos.y + e.altura <= c.min.y) continue;
        Vec3 n;
        if (resolveCircleAABB(e.pos, e.raio, c, &n)) {
            // Remove a componente da velocidade contra a parede (desliza).
            const float vn = e.vel.x * n.x + e.vel.z * n.z;
            if (vn < 0.0f) {
                e.vel.x -= n.x * vn;
                e.vel.z -= n.z * vn;
            }
        }
    }
    if (hasBounds_) {
        const AABB* area = &bounds_;
        if (!bounds_.containsXZ(e.pos)) {
            for (const AABB& s : salas_) {  // [interiores]
                if (s.containsXZ(e.pos)) area = &s;
            }
        }
        e.pos.x = clampf(e.pos.x, area->min.x + e.raio, area->max.x - e.raio);
        e.pos.z = clampf(e.pos.z, area->min.z + e.raio, area->max.z - e.raio);
    }
}

} // namespace warlock
