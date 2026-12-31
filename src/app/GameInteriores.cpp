// [interiores] Prédios em que dá para entrar (#180): porta na fachada, sala, saída e save.
// Regras e dados em backend/interior/Interior; formato em docs/MODDING.md.
#include "Game.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace warlock {

// Coloca os interiores do mundo atual. Roda depois do cenário (precisa dos portais) e antes dos NPCs.
void Game::placeBuildings() {
    setInterior(-1);
    alvoPorta_ = false;
    std::vector<InteriorAvoid> evitar;
    for (const Portal& p : arcano_.layout().portais) evitar.push_back({p.pos, 5.0f});
    if (realm_.current() == data_.mundos.initial()) {
        const ShopSpots loja = placeShop(layout());
        evitar.push_back({loja.vendedor, 3.0f});
        evitar.push_back({loja.bau, 3.5f});
    }
    std::vector<std::string> avisos;
    predios_ = placeInteriors(data_.interiores, realm_.current(), layout(), catalogoAtual(), evitar, &avisos);
    for (const std::string& a : avisos) TraceLog(LOG_WARNING, "[interiores] %s", a.c_str());
    for (const InteriorSite& s : predios_) {
        for (const AABB& c : interiorColliders(s, catalogoAtual())) world_.addCollider(c);
        world_.addRoom(s.sala());
        TraceLog(LOG_INFO, "[interiores] %s: porta em (%.1f, %.1f)", s.def->id.c_str(), s.porta.x, s.porta.z);
    }
    interioresFx_.setSites(predios_);
    renderer().setExtraSigns(fe::InteriorRenderer::signs(predios_));
}

const CityDefs& Game::catalogoAtual() const { return emEldoria() ? data_.eldoria.cidade : data_.cidade; }

const InteriorSite* Game::interiorAtual() const {
    return interior_ >= 0 && interior_ < static_cast<int>(predios_.size()) ? &predios_[static_cast<size_t>(interior_)] : nullptr;
}

// Só o estado (luz ambiente e onde se renasce); quem chama move o jogador.
void Game::setInterior(int i) {
    if (i == interior_) return;
    interior_ = i;
    if (const InteriorSite* s = interiorAtual()) {
        env_.setAmbience(s->def->ambiente);
        combat_.setRespawnPoint(s->entrada(), 0.0f);
    } else {
        interior_ = -1;
        env_.setAmbience(catalogoAtual().mundo.ambiente);
        combat_.setRespawnPoint(layout().spawnPoint(), 0.0f);
    }
}

void Game::enterInterior(int i, const Vec3& pos, float yaw) {
    Entity* p = world_.player();
    if (!p || i < 0 || i >= static_cast<int>(predios_.size())) return;
    if (p->montaria.ativa()) dismount(world_, *p);  // a montaria espera lá fora
    setInterior(i);
    movePlayerThroughDoor(pos, yaw);
}

void Game::leaveInterior() {
    const InteriorSite* s = interiorAtual();
    if (!s) return;
    const Vec3 degrau = s->degrau;
    const float yaw = yawFromDirection(s->normal);
    setInterior(-1);
    movePlayerThroughDoor(degrau, yaw);
}

void Game::movePlayerThroughDoor(const Vec3& pos, float yaw) {
    Entity* p = world_.player();
    if (!p) return;
    p->pos = pos;
    p->vel = Vec3{};
    p->yaw = yaw;
    camera_.reset(*p);
    camera_.setYawPitch(yaw, 0.28f);
    alvoPorta_ = false;
    fade_ = 1.0f;  // a troca acontece no preto
}

// Por frame, depois dos outros alvos do E (item, NPC, portal, baú e doma têm prioridade).
void Game::updateInteriores() {
    debugInteriores();
    alvoPorta_ = false;
    const Entity* p = world_.player();
    if (!p || !p->combate.vivo || !p->noChao || p->pilotando || conversa_.active() || realm_.traveling() || portalMenu_ ||
        arena_ || alvoChao_ != 0 || alvoInteracao_ != kInvalidEntity || alvoPortal_ >= 0 || bauAoAlcance_ ||
        alvoDoma_ != kInvalidEntity) {
        return;
    }
    const float alcance = data_.interiores.alcancePorta();
    if (const InteriorSite* s = interiorAtual()) {
        alvoPorta_ = distanceXZ(p->pos, s->portaDentro()) <= alcance;
        if (alvoPorta_ && IsKeyPressed(KEY_E)) {
            audio_.play("porta_veiculo");
            leaveInterior();
        }
        return;
    }
    for (size_t i = 0; i < predios_.size(); ++i) {
        const InteriorSite& s = predios_[i];
        if (distanceXZ(p->pos, s.porta) > alcance || p->pos.y > s.porta.y + 1.5f) continue;
        alvoPorta_ = true;
        portaAlvo_ = static_cast<int>(i);
        if (IsKeyPressed(KEY_E)) {
            audio_.play("porta_veiculo");
            enterInterior(portaAlvo_, s.entrada(), 0.0f);
        }
        return;
    }
}

// Onde o ponto aparece no mapa da cidade: o que está dentro de um prédio fica na porta dele.
Vec3 Game::posNoMapa(const Vec3& pos) const {
    const int i = interiorAt(predios_, pos);
    return i >= 0 ? predios_[static_cast<size_t>(i)].degrau : pos;
}

// WARLOCK_DEBUG_INTERIOR=<id> entra no prédio; <id>:porta para em frente à porta (prints).
// WARLOCK_DEBUG_INTERIOR_POS=x,z,graus põe o jogador num ponto da sala.
void Game::debugInteriores() {
    static const char* pedido = std::getenv("WARLOCK_DEBUG_INTERIOR");
    static bool feito = false;
    if (!pedido || feito || elapsed_ < 0.3f) return;
    feito = true;
    const std::string spec = pedido;
    const size_t dp = spec.find(':');
    const int i = interiorIndex(predios_, spec.substr(0, dp));
    if (i < 0) return;
    const InteriorSite& s = predios_[static_cast<size_t>(i)];
    camera_.setEnabled(false);
    if (dp != std::string::npos) {
        movePlayerThroughDoor(s.degrau + s.normal * 1.5f, yawFromDirection(s.normal * -1.0f));
        return;
    }
    Vec3 pos = s.entrada();
    float yaw = 0.0f;
    if (const char* v = std::getenv("WARLOCK_DEBUG_INTERIOR_POS")) {
        float x = 0.0f, z = 0.0f, g = 0.0f;
        if (std::sscanf(v, "%f,%f,%f", &x, &z, &g) == 3) {
            pos = s.toWorld({x, 0.0f, z});
            yaw = g * kPi / 180.0f;
        }
    }
    enterInterior(i, pos, yaw);
}

} // namespace warlock
