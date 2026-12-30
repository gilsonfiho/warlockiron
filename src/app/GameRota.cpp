// [rota] Ponto marcado no mapa e a rota até ele (#190): um destino por mundo.
#include <cmath>
#include <cstdlib>

#include "Game.hpp"

namespace warlock {
namespace {

constexpr float kChegou = 6.0f;      // m: perto o bastante para apagar o destino
constexpr float kRefazer = 2.0f;     // m andados até recalcular o caminho
constexpr float kIntervalo = 0.25f;  // s entre dois cálculos

} // namespace

void Game::resetRota() {
    grade_.clear();
    rota_.clear();
    hud_.minimap().rota.clear();
}

void Game::setDestino(const Vec3& pos) {
    destinos_[realm_.current()] = Vec3{pos.x, 0.0f, pos.z};
    rota_.clear();
    updateRota();
}

void Game::clearDestino() {
    destinos_.erase(realm_.current());
    rota_.clear();
    hud_.minimap().rota.clear();
}

const Vec3* Game::destino() const {
    const auto it = destinos_.find(realm_.current());
    return it != destinos_.end() ? &it->second : nullptr;
}

void Game::updateRota() {
    std::vector<Vector2>& tracado = hud_.minimap().rota;
    tracado.clear();
    const Entity* p = world_.player();
    const Vec3* alvo = destino();
    if (!p || !alvo || arena_) return;
    const Vec3 aqui = posNoMapa(p->pos);
    if (flow_.current() == Screen::Jogo && interior_ < 0 && distanceXZ(aqui, *alvo) <= kChegou) {
        combatFx_.pushNotice(p->pos, "Você chegou ao destino", {});
        audio_.play("saque");
        clearDestino();
        return;
    }
    const double agora = elapsed_;
    if (rota_.empty() || (distanceXZ(aqui, rotaDe_) > kRefazer && agora - rotaEm_ >= kIntervalo)) {
        if (grade_.empty()) grade_.build(layout());
        rota_ = grade_.find(aqui, *alvo);
        if (rota_.empty()) rota_ = {aqui, *alvo};  // sem caminho: pelo menos a direção
        rotaDe_ = aqui;
        rotaEm_ = agora;
    }
    // O começo do traço acompanha o jogador entre um cálculo e outro.
    for (const Vec3& v : rota_) tracado.push_back({v.x, v.z});
    tracado.front() = {aqui.x, aqui.z};
}

// Clique no mapa: esquerdo marca (num lugar com sigla, a porta dele), direito apaga.
void Game::updateMapaClique() {
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        if (destino()) {
            clearDestino();
            sons_.back();
        }
        return;
    }
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;
    const fe::ui::MapScreen::Info info = mapaInfo();
    Vector2 ponto{};
    if (!mapaUi_.pointAt(fonts_, info, GetMousePosition(), ponto)) return;
    if (const Vec3* atual = destino(); atual && std::hypot(atual->x - ponto.x, atual->z - ponto.y) <= 5.0f) {
        clearDestino();  // clicar de novo na marca tira
        sons_.back();
        return;
    }
    setDestino({ponto.x, 0.0f, ponto.y});
    sons_.confirm();
}

// WARLOCK_DEBUG_DESTINO=x,z marca o destino (prints).
void Game::debugRota() {
    static const char* pedido = std::getenv("WARLOCK_DEBUG_DESTINO");
    static bool feito = false;
    if (!pedido || feito || elapsed_ < 0.3f || !world_.player()) return;
    feito = true;
    char* resto = nullptr;
    const float x = std::strtof(pedido, &resto);
    if (resto && *resto == ',') setDestino({x, 0.0f, std::strtof(resto + 1, nullptr)});
}

} // namespace warlock
