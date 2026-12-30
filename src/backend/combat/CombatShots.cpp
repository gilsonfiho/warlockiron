// [#124] Tiro com projétil (arco, besta): o golpe prepara, solta e a flecha voa até acertar
// alguém, bater numa parede ou perder a força. O dano sai da arma e do golpe do disparo.
#include <algorithm>
#include <cmath>

#include "combat/CombatSystem.hpp"

namespace warlock {
namespace {

constexpr float kAlturaDisparo = 0.80f;  // fração da altura do corpo: a linha dos ombros
constexpr float kAlturaAlvo = 0.62f;     // onde a flecha mira no alvo
constexpr float kFolgaAlcance = 3.0f;    // m além do alcance até a flecha começar a cair
constexpr float kQueda = 14.0f;          // m/s² depois disso
constexpr float kGrossura = 0.08f;       // m somados ao raio do corpo no teste de acerto
constexpr float kVidaCravada = 1.4f;     // s que a flecha fica presa onde parou
constexpr float kVidaMaxima = 4.0f;      // s de voo

float length3(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

Vec3 towards(const Vec3& de, const Vec3& para, const Vec3& senao) {
    const Vec3 d = para - de;
    const float len = length3(d);
    return len > 1e-4f ? d / len : senao;
}

Vec3 chest(const Entity& e) { return e.pos + Vec3{0.0f, e.altura * kAlturaAlvo + e.elevacao, 0.0f}; }

// Fração (0..1) do segmento em que ele entra no cilindro do corpo; > 1 se não entra.
float hitBody(const Vec3& p0, const Vec3& p1, const Entity& e) {
    const float r = e.raio + kGrossura;
    const float dx = p1.x - p0.x, dz = p1.z - p0.z;
    const float fx = p0.x - e.pos.x, fz = p0.z - e.pos.z;
    const float a = dx * dx + dz * dz;
    const float c = fx * fx + fz * fz - r * r;
    float t = 0.0f;
    if (c > 0.0f) {
        const float b = fx * dx + fz * dz;
        const float delta = b * b - a * c;
        if (a < 1e-9f || delta < 0.0f) return 2.0f;
        t = (-b - std::sqrt(delta)) / a;
        if (t < 0.0f || t > 1.0f) return 2.0f;
    }
    const float y = p0.y + (p1.y - p0.y) * t;
    const float pes = e.pos.y + e.elevacao;
    return y >= pes - 0.2f && y <= pes + e.altura + 0.3f ? t : 2.0f;
}

} // namespace

void CombatSystem::clearProjectiles() {
    tiros_.clear();
    projeteis_.clear();
}

void CombatSystem::updateShots(World& world, float dt) {
    for (size_t i = 0; i < tiros_.size();) {
        const PendingShot& t = tiros_[i];
        Entity* a = world.get(t.atirador);
        // Morreu, foi atordoado, montou, entrou num veículo ou trocou de arma com a corda puxada: o tiro não sai.
        if (!a || !a->combate.vivo || a->combate.atordoado > 0.0f || a->pilotando || a->montaria.ativa() ||
            weaponFor(world, *a).id != t.arma) {
            if (a) a->combate.faltaSoltar = a->combate.preparoTiro = 0.0f;
            tiros_.erase(tiros_.begin() + static_cast<long>(i));
            continue;
        }
        // Acompanha o alvo com a mira, mesmo andando para outro lado.
        const Entity* alvo = world.get(t.alvo);
        a->yaw = alvo && canHarm(world, *a, *alvo) ? yawFromDirection(alvo->pos - a->pos) : t.yaw;
        a->combate.faltaSoltar -= dt;
        if (a->combate.faltaSoltar > 0.0f) {
            ++i;
            continue;
        }
        a->combate.faltaSoltar = 0.0f;
        release(world, *a, t);
        tiros_.erase(tiros_.begin() + static_cast<long>(i));
    }
}

void CombatSystem::release(World& world, Entity& a, const PendingShot& t) {
    const CombatDefs& d = defs(world);
    const WeaponDef* w = d.find(t.arma);
    if (!w) return;
    // O alvo pode ter morrido ou se escondido enquanto a corda era puxada: procura de novo.
    const Entity* alvo = findTarget(world, a, t.alcance, t.angulo);
    Projectile p;
    p.id = proximoProjetil_++;
    p.atirador = a.id;
    p.alvo = alvo ? alvo->id : kInvalidEntity;
    p.tipo = w->projetil.tipo;
    p.arma = w->id;
    p.golpe = t.golpe;
    p.dano = rawDamage(world, a, *w, d.findStrike(t.golpe));
    p.origem = p.pos = a.pos + Vec3{0.0f, a.altura * kAlturaDisparo * (a.agachado ? 0.7f : 1.0f), 0.0f};
    p.alcance = t.alcance + a.raio + kFolgaAlcance;
    const Vec3 frente = directionFromYaw(a.yaw);
    p.vel = (alvo ? towards(p.pos, chest(*alvo), frente) : frente) * w->projetil.velocidade;
    a.combate.disparos++;
    eventos_.push_back({CombatEventType::Disparo, a.id, p.alvo, 0.0f, p.origem, std::string()});
    projeteis_.push_back(std::move(p));
}

void CombatSystem::updateProjectiles(World& world, float dt) {
    for (Projectile& p : projeteis_) {
        p.tempo += dt;
        if (p.cravado) continue;
        const Entity* atirador = world.get(p.atirador);
        if (!atirador || !atirador->combate.vivo) {  // sem dono, não fere mais ninguém
            p.tempo = kVidaMaxima;
            continue;
        }
        const Entity* alvo = world.get(p.alvo);
        if (p.percorrido > p.alcance) {
            p.vel.y -= kQueda * dt;
        } else if (alvo && canHarm(world, *atirador, *alvo)) {
            const float v = length3(p.vel);
            p.vel = towards(p.pos, chest(*alvo), p.vel / std::max(v, 1e-4f)) * v;
        }
        const Vec3 fim = p.pos + p.vel * dt;
        float parada = world.raycast(p.pos, fim);
        const float chao = world.groundHeight(fim);
        if (fim.y < chao && p.pos.y > fim.y) {
            parada = std::min(parada, clampf((p.pos.y - chao) / (p.pos.y - fim.y), 0.0f, 1.0f));
        }
        EntityId atingido = kInvalidEntity;
        for (const Entity& b : world.entities()) {
            if (!canHarm(world, *atirador, b)) continue;
            const float t = hitBody(p.pos, fim, b);
            if (t <= 1.0f && t < parada) {
                parada = t;
                atingido = b.id;
            }
        }
        const float t = std::min(parada, 1.0f);
        p.pos = p.pos + (fim - p.pos) * t;
        p.percorrido += length3(p.vel) * dt * t;
        if (parada > 1.0f) continue;
        p.cravado = true;
        p.tempo = 0.0f;
        if (atingido == kInvalidEntity) {
            p.alvo = kInvalidEntity;
            continue;
        }
        p.alvo = atingido;
        Entity* a = world.get(p.atirador);
        Entity* b = world.get(atingido);
        const CombatDefs& d = defs(world);
        if (const WeaponDef* w = d.find(p.arma)) landStrike(world, *a, *b, *w, d.findStrike(p.golpe), p.dano);
    }
    projeteis_.erase(std::remove_if(projeteis_.begin(), projeteis_.end(),
                                    [](const Projectile& p) { return p.tempo >= (p.cravado ? kVidaCravada : kVidaMaxima); }),
                     projeteis_.end());
}

} // namespace warlock
