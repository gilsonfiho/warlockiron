// [sopro] Fogo do dragão (issue #178): clique esquerdo montado, mira pela câmera, efeito e som.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Convert.hpp"
#include "Game.hpp"

namespace warlock {

Vec3 Game::miraSopro() const {
    const Entity* p = world_.player();
    const BreathDef* b = p ? MountBreath::defFor(world_, *p) : nullptr;
    if (!b) return Vec3{0.0f, 0.0f, 1.0f};
    if (!p->montaria.voando) {
        // No chão a câmera olha de cima: o jato sai quase rente e só sobe quando ela olha para o alto.
        Vec3 d = directionFromYaw(camera_.yaw());
        d.y = clampf(0.2f - camera_.pitch(), -0.05f, 0.6f);
        return normalize(d);
    }
    // Voando, vai para o ponto do cenário no centro da tela.
    constexpr float kLonge = 80.0f;
    const Camera3D& cam = camera_.camera();
    const Vec3 olho = fe::fromRl(cam.position);
    const Vec3 frente = normalize(fe::fromRl(cam.target) - olho);
    const Vec3 boca = MountBreath::mouth(*p, *b);
    const float antes = std::max(1.0f, dot(boca - olho, frente) + 1.0f);  // nada entre a câmera e o dragão conta
    const Vec3 de = olho + frente * antes;
    float t = std::min(1.0f, world_.raycast(de, de + frente * kLonge)) * kLonge;
    if (frente.y < -1e-3f) t = std::min(t, std::max(0.0f, de.y / -frente.y));
    const Vec3 d = de + frente * t - boca;
    return length(d) > 0.5f ? normalize(d) : frente;
}

void Game::updateSopro(bool controla) {
    debugSopro();
    const Entity* p = world_.player();
    if (!p || !controla || !p->combate.vivo || p->pilotando || !playerInput_.attackPressed()) return;
    if (MountBreath::defFor(world_, *p)) soproPedido_ = true;
}

void Game::fixedSopro(float dt) {
    Entity* p = world_.player();
    if (!p) return;
    const Vec3 mira = miraSopro();
    if (soproPedido_) {
        soproPedido_ = false;
        const BreathResult r = MountBreath::start(world_, combat_, *p, mira);
        if (r == BreathResult::Ok) {
            audio_.playAt("sopro_fogo", fe::toRl(p->pos));
        } else if (const BreathDef* b = MountBreath::defFor(world_, *p); b && r == BreathResult::Bloqueado) {
            combatFx_.pushNotice(p->pos, b->nome, {"Libera no nível " + std::to_string(b->nivel)});
        } else if (r == BreathResult::SemEnergia) {
            combatFx_.pushNotice(p->pos, "Sem energia", {b->nome + " gasta " + std::to_string(static_cast<int>(b->energia))});
        }
    }
    MountBreath::update(world_, combat_, p->id, mira, dt);
}

void Game::updateSoproFx(float dt) {
    const Entity* p = world_.player();
    const BreathDef* b = p ? MountBreath::defFor(world_, *p) : nullptr;
    Vector3 boca{}, dir{0, 0, 1};
    if (b && !montariasFx_.mouth(*p, &boca, &dir)) b = nullptr;
    soproFx_.update(dt, world_, b ? p : nullptr, b, boca, dir);
}

// Com WARLOCK_DEBUG_MONTARIA=dragao_rubro: sobe o nível e cospe assim que a recarga deixa.
// WARLOCK_DEBUG_SOPRO_POS=x,z,yaw leva para um ponto do mapa.
// WARLOCK_DEBUG_SOPRO_ALVO=<mob> põe três mobs à frente; WARLOCK_DEBUG_SOPRO_DIST=<m> diz a que distância.
void Game::debugSopro() {
    static const bool ligado = std::getenv("WARLOCK_DEBUG_SOPRO") != nullptr;
    static bool feito = false;
    Entity* p = world_.player();
    if (!ligado || !p || elapsed_ < std::max(1.0f, debugShotTime_ - 0.9f)) return;
    const BreathDef* b = MountBreath::defFor(world_, *p);
    if (!b) return;
    if (!feito) {
        feito = true;
        p->progresso.nivel = std::max(p->progresso.nivel, b->nivel);
        camera_.setEnabled(false);
        float x = 0.0f, z = 0.0f, yaw = 0.0f;
        if (const char* v = std::getenv("WARLOCK_DEBUG_SOPRO_POS"); v && std::sscanf(v, "%f,%f,%f", &x, &z, &yaw) == 3) {
            p->pos.x = x;
            p->pos.z = z;
            if (debugVoo_ <= 0.0f) p->pos.y = world_.supportHeight(p->pos, p->raio, p->pos.y);
            p->yaw = yaw;
            camera_.reset(*p);
            camera_.setYawPitch(yaw, 0.32f);
        }
        const char* mob = std::getenv("WARLOCK_DEBUG_SOPRO_ALVO");
        const char* dist = std::getenv("WARLOCK_DEBUG_SOPRO_DIST");
        const float longe = dist ? static_cast<float>(std::atof(dist)) : 11.0f;
        if (const MobDef* def = mob ? data_.mobs.find(mob) : nullptr) {
            const Vec3 f = directionFromYaw(p->yaw), l{f.z, 0.0f, -f.x};
            for (int i = -1; i <= 1; ++i) {
                Vec3 pos = p->pos + f * (longe + 1.2f * static_cast<float>(std::abs(i))) + l * (1.8f * static_cast<float>(i));
                pos.y = 0.0f;
                mobs_.spawnMob(world_, npcs_, *def, pos);
            }
        }
    }
    if (elapsed_ > debugShotTime_ + 0.1f && p->montaria.sopro.recarga <= 0.0f) soproPedido_ = true;
}

} // namespace warlock
