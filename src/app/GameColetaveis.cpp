// [coletaveis] Itens escondidos pelo mapa (#179): colocação, coluna de luz e depuração.
// Regras em backend/item/Collectible; pegar e desenhar o item é igual ao saque (GameInventory.cpp).
#include "Game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "rlgl.h"

namespace warlock {

namespace {
constexpr float kFeixeVisivel = 130.0f;  // m: além disso a luz já sumiu na névoa
}

// Uma vez por mundo, com o jogador já nele: a raça escolhe o item e o save diz o que já foi pego.
void Game::placeColetaveis() {
    const Entity* p = world_.player();
    if (coletaveisProntos_ || !p) return;
    coletaveisProntos_ = true;
    std::vector<std::string> avisos;
    const std::vector<CollectibleSite> sites = placeCollectibles(data_.coletaveis, realm_.current(), layout(), &avisos);
    for (const std::string& a : avisos) TraceLog(LOG_WARNING, "[coletaveis] %s", a.c_str());
    for (const CollectibleSite& s : sites) {
        const ItemDef* d = collectibleItem(*s.def, data_.itens, p->racaId);
        if (!d || coletados_.count(s.def->id)) continue;
        chao_.place(d->id, s.pos, s.def->id);
        TraceLog(LOG_INFO, "[coletaveis] %s: %s em (%.1f, %.1f, %.1f)", s.def->id.c_str(), d->id.c_str(), s.pos.x, s.pos.y, s.pos.z);
    }
    // WARLOCK_DEBUG_COLETAVEL=<id> leva o jogador para junto do item (prints).
    static const char* pedido = std::getenv("WARLOCK_DEBUG_COLETAVEL");
    if (!pedido) return;
    for (const CollectibleSite& s : sites) {
        if (s.def->id != pedido) continue;
        Entity* j = world_.player();
        const float recuo = s.def->onde == CollectibleSpot::Telhado ? 0.8f : 0.0f;
        j->pos = s.pos + Vec3{0.0f, 0.05f, -recuo};
        j->vel = Vec3{};
        j->yaw = 0.0f;
        setupPlayerCamera();
    }
}

// Coluna de luz fina que passa da borda do telhado, para ser notada da rua.
void Game::drawFeixeColetavel(const GroundItem& g, Color cor) const {
    const float altura = data_.coletaveis.feixe();
    const Vector3 cam = activeCamera().position;
    const float dist = std::hypot(g.pos.x - cam.x, g.pos.z - cam.z);
    if (altura <= 0.0f || dist > kFeixeVisivel) return;
    const float perto = std::clamp((dist - 3.0f) / 12.0f, 0.3f, 1.0f);  // de perto o item já se mostra sozinho
    const float forca = perto * (1.0f - dist / kFeixeVisivel) * (0.85f + 0.15f * std::sin(static_cast<float>(elapsed_) * 1.6f));
    const Vector3 pe{g.pos.x, g.pos.y + 0.05f, g.pos.z};
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    // Camadas cada vez mais curtas e finas: a luz se apaga para cima sem borda.
    for (int k = 0; k < 4; ++k) {
        const float f = 1.0f - 0.22f * static_cast<float>(k);
        DrawCylinderEx(pe, Vector3{pe.x, pe.y + altura * f, pe.z}, 0.13f * f, 0.02f, 10, Fade(cor, 0.13f * forca));
    }
    EndBlendMode();
    rlEnableDepthMask();
}

} // namespace warlock
