#include "mount/MountBreath.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace warlock {
namespace {

constexpr float kGiroMira = 5.0f;      // rad/s: o jato persegue a mira sem saltar
constexpr float kPescocoLado = 1.25f;  // rad para cada lado do corpo
constexpr float kPescocoCima = 0.6f;
constexpr float kPescocoBaixo = 1.25f;
constexpr float kAjuda = 0.55f;        // rad: inimigo tão perto da mira atrai o jato

Vec3 chest(const Entity& e) { return e.pos + Vec3{0.0f, e.altura * 0.55f + e.elevacao, 0.0f}; }

Vec3 fromAngles(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}

// Leva a direção para dentro do que o pescoço alcança.
Vec3 clampNeck(const Entity& e, const Vec3& dir) {
    const float yaw = lengthXZ(dir) > 1e-4f ? yawFromDirection(dir) : e.yaw;
    const float pitch = std::asin(clampf(dir.y, -1.0f, 1.0f));
    return fromAngles(e.yaw + clampf(angleDelta(e.yaw, yaw), -kPescocoLado, kPescocoLado),
                      clampf(pitch, -kPescocoBaixo, kPescocoCima));
}

float angleBetween(const Vec3& a, const Vec3& b) { return std::acos(clampf(dot(a, b), -1.0f, 1.0f)); }

// Até onde o jato vai nessa direção: parede, telhado ou chão param a chama.
float reach(const World& world, const Entity& e, const Vec3& boca, const Vec3& dir, float alcance, bool* parou) {
    *parou = false;
    // A cabeça pode atravessar uma parede fina: do corpo até a boca o caminho também precisa estar livre.
    const Vec3 corpo{e.pos.x, boca.y, e.pos.z};
    if (world.raycast(corpo, boca) <= 1.0f) {
        *parou = true;
        return 0.0f;
    }
    float r = alcance;
    const float t = world.raycast(boca, boca + dir * alcance);
    if (t <= 1.0f) {
        r = alcance * t;
        *parou = true;
    }
    if (dir.y < -1e-3f) {
        const float chao = (boca.y - world.groundHeight(boca + dir * r)) / -dir.y;
        if (chao < r) {
            r = std::max(0.0f, chao);
            *parou = true;
        }
    }
    return r;
}

} // namespace

const BreathDef* MountBreath::defFor(const World& world, const Entity& e) {
    const GameData* d = world.data();
    if (!d || !e.montaria.ativa()) return nullptr;
    const MountDef* m = d->montarias.find(e.montaria.id);
    return m && m->sopro.ativo() ? &m->sopro : nullptr;
}

Vec3 MountBreath::mouth(const Entity& e, const BreathDef& b) {
    const float c = std::cos(e.yaw), s = std::sin(e.yaw);
    return e.pos + Vec3{b.boca.x * c + b.boca.z * s, b.boca.y, -b.boca.x * s + b.boca.z * c};
}

Vec3 MountBreath::aim(const World& world, const CombatSystem& combat, const Entity& e, const BreathDef& b,
                      const Vec3& mira) {
    const Vec3 boca = mouth(e, b);
    const Vec3 pedida = length(mira) > 1e-4f ? normalize(mira) : directionFromYaw(e.yaw);
    Vec3 melhor = pedida;
    float menor = kAjuda;
    for (const Entity& a : world.entities()) {
        if (!combat.canHarm(world, e, a)) continue;
        const Vec3 d = chest(a) - boca;
        const float dist = length(d);
        if (dist < 0.1f || dist > b.alcance + a.raio) continue;
        const float ang = angleBetween(d / dist, pedida);
        if (ang >= menor || world.raycast(boca, chest(a)) <= 1.0f) continue;
        menor = ang;
        melhor = d / dist;
    }
    return clampNeck(e, melhor);
}

bool MountBreath::hits(const World& world, const Entity& e, const BreathDef& b, const Entity& alvo) {
    const BreathState& s = e.montaria.sopro;
    const Vec3 boca = mouth(e, b);
    const Vec3 peito = chest(alvo);
    const Vec3 d = peito - boca;
    const float ao_longo = dot(d, s.dir);
    const float folga = alvo.raio + 0.35f;
    if (ao_longo > -folga && ao_longo <= s.alcance + folga) {
        const float fora = length(d - s.dir * ao_longo);
        const float largura = std::tan(b.angulo * 0.5f * kPi / 180.0f) * std::max(0.0f, ao_longo);
        // meia altura do corpo: o jato que passa pelas pernas também queima
        const float corpo = std::max(folga, alvo.altura * 0.45f);
        if (fora <= largura + corpo && world.raycast(boca, peito) > 1.0f) return true;
    }
    if (!s.espalha) return false;
    // Onde o jato bate, o fogo se espalha.
    const Vec3 fim = boca + s.dir * std::max(0.0f, s.alcance - 0.3f);
    if (distanceXZ(fim, alvo.pos) > b.raioImpacto + alvo.raio) return false;
    if (fim.y < alvo.pos.y - 1.5f || fim.y > alvo.pos.y + alvo.altura + 1.5f) return false;
    return world.raycast(fim, peito) > 1.0f;
}

BreathResult MountBreath::start(World& world, const CombatSystem& combat, Entity& e, const Vec3& mira) {
    const BreathDef* b = defFor(world, e);
    if (!b) return BreathResult::SemSopro;
    if (!e.combate.vivo) return BreathResult::Morto;
    if (!unlocked(e, *b)) return BreathResult::Bloqueado;
    BreathState& s = e.montaria.sopro;
    if (s.fase != BreathPhase::Nenhuma) return BreathResult::Ocupado;
    if (s.recarga > 0.0f) return BreathResult::Recarga;
    if (e.stats.energia < b->energia) return BreathResult::SemEnergia;
    e.stats.energia -= b->energia;
    s.fase = BreathPhase::Preparo;
    s.tempo = 0.0f;
    s.proximo = 0.0f;
    s.alcance = 0.0f;
    s.espalha = false;
    s.dir = aim(world, combat, e, *b, mira);
    s.recarga = b->recarga;  // conta a partir do início
    s.usos++;
    return BreathResult::Ok;
}

void MountBreath::update(World& world, CombatSystem& combat, EntityId id, const Vec3& mira, float dt) {
    Entity* e = world.get(id);
    if (!e) return;
    BreathState& s = e->montaria.sopro;
    s.recarga = std::max(0.0f, s.recarga - dt);
    if (s.fase == BreathPhase::Nenhuma) return;
    const BreathDef* b = defFor(world, *e);
    if (!b || !e->combate.vivo) {  // desmontou ou caiu no meio do sopro
        s.fase = BreathPhase::Nenhuma;
        s.alcance = 0.0f;
        return;
    }
    s.tempo += dt;
    // Parado, o corpo acompanha a mira; andando ou voando, quem vira é o pescoço.
    if (e->velocidadeAtual < 0.5f && lengthXZ(mira) > 1e-3f) {
        const float d = angleDelta(e->yaw, yawFromDirection(mira));
        const float passo = world.physics().velocidadeGiro * 0.3f * dt;
        e->yaw += clampf(d, -passo, passo);
    }
    const Vec3 alvo = aim(world, combat, *e, *b, mira);
    const float ang = angleBetween(s.dir, alvo);
    if (ang > 1e-4f) s.dir = normalize(lerp(s.dir, alvo, std::min(1.0f, kGiroMira * dt / ang)));
    s.dir = clampNeck(*e, s.dir);

    if (s.fase == BreathPhase::Preparo) {
        if (s.tempo < b->preparo) return;
        s.fase = BreathPhase::Jato;
        s.tempo = 0.0f;
        s.proximo = b->intervalo;
    }
    bool parou = false;
    const float livre = reach(world, *e, mouth(*e, *b), s.dir, b->alcance, &parou);
    const float frente = s.tempo * b->velocidade;
    s.alcance = std::min(livre, frente);
    s.espalha = parou && frente >= livre;

    s.proximo -= dt;
    if (s.proximo <= 0.0f) {
        s.proximo += b->intervalo;
        const float escala = 1.0f + world.data()->habilidades.regras().escalaPorNivel *
                                        static_cast<float>(std::max(0, e->progresso.nivel - 1));
        std::vector<EntityId> alvos;  // escolhidos antes do dano: matar um não muda a lista
        for (const Entity& a : world.entities()) {
            if (combat.canHarm(world, *e, a) && hits(world, *e, *b, a)) alvos.push_back(a.id);
        }
        for (EntityId aid : alvos) {
            Entity* a = world.get(aid);
            if (!a) continue;
            const float vidaAntes = a->stats.vida;
            combat.applyAbilityDamage(world, *e, *a, b->dano * escala, b->tipoDano, b->nome);
            if (b->efeito.empty()) continue;
            combat.applyEffect(world, *e, *a, b->efeito, std::max(0.0f, vidaAntes - a->stats.vida), b->potencia);
        }
    }
    if (s.tempo >= b->duracao) {
        s.fase = BreathPhase::Nenhuma;
        s.tempo = 0.0f;
        s.alcance = 0.0f;
        s.espalha = false;
    }
}

} // namespace warlock
