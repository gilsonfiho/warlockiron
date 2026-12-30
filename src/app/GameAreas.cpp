// [areas] Áreas restritas (areas.json, issue #87) e reputação do jogador: onde ficam no mapa, a
// barreira, o descanso de quem tem acesso e o aviso de reputação ganha ou perdida.
#include "Game.hpp"

#include <algorithm>
#include <cstdlib>

#include "campaign/AreaFx.hpp"

namespace warlock {

namespace {
constexpr float kFolgaPortal = 12.0f;  // o portal precisa continuar acessível a todos
constexpr float kFolgaNpc = 3.0f;
} // namespace

// Escolhe o lugar das áreas do mundo atual. Espera a rede de portais, que fica pronta no primeiro
// quadro do mundo: a barreira não pode cercar um portal nem um NPC (a campanha passa por eles).
void Game::placeAreas() {
    if (areasProntas_ || !portalNet_.hasRealm(realm_.current())) return;
    areasProntas_ = true;
    areaSites_.clear();
    std::vector<AreaAvoid> evitar{{layout().spawnPoint(), 8.0f}};
    for (const PortalInfo& p : portalNet_.realm(realm_.current())) evitar.push_back({p.pos, kFolgaPortal});
    for (const InteriorSite& s : predios_) evitar.push_back({s.degrau, 3.0f});  // [interiores]
    for (const NpcState& n : npcs_.npcs()) {
        if (n.def.mob) continue;
        evitar.push_back({n.origem, kFolgaNpc + (n.def.comportamento == NpcBehavior::Vagando ? n.def.raioVagar : 0.0f)});
        for (const Vec3& v : n.def.patrulha) evitar.push_back({n.origem + v, kFolgaNpc});
    }
    for (const AreaDef& a : data_.areas.all()) {
        if (a.mundo != realm_.current()) continue;
        AreaSite s;
        if (!placeArea(layout(), a, evitar, s)) {
            TraceLog(LOG_WARNING, "[areas] sem espaço para '%s'", a.id.c_str());
            continue;
        }
        evitar.push_back({s.pos, s.raio + 2.0f});
        areaSites_.push_back(s);
        TraceLog(LOG_INFO, "[areas] %s em (%.0f, %.0f), raio %.1f", a.id.c_str(), s.pos.x, s.pos.z, s.raio);
    }
    // WARLOCK_DEBUG_AREA=<id> leva o jogador para a borda da área (prints).
    if (const char* id = std::getenv("WARLOCK_DEBUG_AREA")) {
        Entity* p = world_.player();
        if (const AreaSite* s = areaSite(id); s && p) {
            p->pos = {s->pos.x, p->pos.y, s->pos.z + (s->def->open(flags_) ? 1.8f : s->raio + 0.2f)};
        }
    }
}

const AreaSite* Game::areaSite(const std::string& id) const {
    for (const AreaSite& s : areaSites_) {
        if (s.def->id == id) return &s;
    }
    return nullptr;
}

// Dentro da área e perto do marco (para os objetivos "chegar").
bool Game::insideArea(const std::string& id) const {
    const AreaSite* s = areaSite(id);
    const Entity* p = world_.player();
    return s && p && s->def->open(flags_) && distanceXZ(p->pos, s->pos) < std::max(2.5f, s->raio * 0.5f);
}

// No passo fixo, depois da física: barra quem não tem acesso e descansa quem tem.
void Game::updateAreas(float dt) {
    placeAreas();
    areaEsbarrao_ = std::max(0.0f, areaEsbarrao_ - dt);
    Entity* p = world_.player();
    if (!p || realm_.traveling()) return;
    for (const AreaSite& s : areaSites_) {
        if (!s.def->visible(flags_)) continue;
        if (s.def->open(flags_)) {
            if (s.contains(p->pos) && p->combate.vivo) {
                p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + s.def->vidaPorSegundo * dt);
                p->stats.energia = std::min(p->stats.energiaMax, p->stats.energia + s.def->energiaPorSegundo * dt);
            }
            continue;
        }
        Vec3 fora = p->pos;
        if (!pushOutOfArea(s, p->raio, fora)) continue;
        if (conduzindo_.active()) {  // o carro não passa: desce e fica do lado de fora
            exitVehicle();
            fora = p->pos;
            pushOutOfArea(s, p->raio, fora);
        }
        p->pos = fora;
        if (areaEsbarrao_ <= 0.0f) {
            combatFx_.pushNotice(p->pos, s.def->nome, {s.def->negado});
            audio_.play(data_.portais.sounds().negado);
            areaEsbarrao_ = 5.0f;
        }
    }
}

void Game::drawAreas() const {
    for (const AreaSite& s : areaSites_) {
        if (!s.def->visible(flags_)) continue;
        const bool perto = distanceXZ(world_.player() ? world_.player()->pos : s.pos, s.pos) < s.raio + 3.0f;
        const float brilho = perto ? std::clamp(areaEsbarrao_ - 4.0f, 0.0f, 1.0f) : 0.0f;
        fe::drawArea(s, s.def->open(flags_), brilho, world_.groundHeight(s.pos), static_cast<float>(elapsed_));
    }
}

// Junta o que mudou num aviso só ("Conselho Neon +15  ·  Círculo Élfico -10").
void Game::notifyReputation() {
    std::string detalhe;
    for (const Reputation::Change& c : reputacao_.takeChanges()) {
        const FactionDef* f = data_.faccoes.find(c.faccao);
        if (!detalhe.empty()) detalhe += "  ·  ";
        detalhe += (f ? f->nome : c.faccao) + (c.delta > 0 ? " +" : " ") + std::to_string(c.delta);
    }
    if (!detalhe.empty()) missoesHud_.notify(fe::ui::QuestHud::Aviso::Reputacao, detalhe, "");
}

} // namespace warlock
