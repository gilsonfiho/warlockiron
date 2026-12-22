#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

// [eldoria] Mundos do jogo (assets/data/mundos.json): a cidade (Nexo) e
// Eldoria, ligados pelos portais. Só dados e regras, sem raylib: é o que o
// servidor vai precisar para saber em que mundo cada jogador está.
struct RealmArrivalText {
    std::string titulo;
    std::string texto;
};

struct RealmDef {
    std::string id;
    std::string nome;
    std::string subtitulo;
    std::string gerador = "cidade";  // "cidade" ou "eldoria"
    std::string arquivo;             // dados do gerador (eldoria.json)
    uint64_t seed = 0;               // 0 = seed de mundo.json
    std::string lore;                // id da crônica em lore.json
    std::string destino;             // mundo ao atravessar um portal daqui
    RealmArrivalText chegada;
    std::vector<std::string> carregando;  // frases da tela de carregamento
    bool temAmbiente = false;             // false = ambiente de mundo.json
    AmbienceDefs ambiente;
};

struct RealmRules {
    float raioPortal = 3.2f;         // m do centro do anel para aparecer o prompt
    float distanciaChegada = 4.5f;   // m à frente do portal onde o jogador surge
    float duracaoSaida = 0.7f;       // s: vórtice e flash antes de trocar o mundo
    float duracaoCarregando = 1.1f;  // s: tela de carregamento
    float duracaoChegada = 1.0f;     // s: clarão se desfazendo no mundo novo
    bool montariasAtravessam = true;
    bool veiculosAtravessam = false;
};

struct RealmTexts {
    std::string promptAtravessar = "Atravessar portal";
    std::string promptVoltar = "Voltar";
    std::string carregando;
    std::string descoberta;
    std::string veiculoFica;
    std::string glossarioRotulo;
    std::string glossarioVisitado;
    std::string glossarioNaoVisitado;
};

class RealmDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const std::vector<RealmDef>& all() const { return mundos_; }
    const RealmDef* find(const std::string& id) const;
    const std::string& initial() const { return inicial_; }
    const RealmRules& rules() const { return regras_; }
    const RealmTexts& texts() const { return textos_; }
    // Mundo do id, ou o inicial se o id não existir (save antigo ou corrompido).
    const RealmDef* findOrInitial(const std::string& id) const;
    // Mundo cuja crônica (lore.json) é `loreId`, ou nullptr.
    const RealmDef* findByLore(const std::string& loreId) const;

private:
    std::vector<RealmDef> mundos_;
    std::string inicial_ = "nexo";
    RealmRules regras_;
    RealmTexts textos_;
};

// Fases da travessia: vórtice/flash no mundo antigo, tela de carregamento
// (o mundo é trocado no começo dela) e clarão se desfazendo no mundo novo.
enum class TravelPhase { Nenhuma, Saindo, Carregando, Chegando };
// O que o Game precisa fazer depois de `RealmTravel::update`.
enum class TravelStep { Nada, Trocar, Terminou };

// Ponto de retorno: o portal da cidade por onde o jogador saiu.
struct ReturnPoint {
    bool valido = false;
    std::string mundo;
    int portal = -1;
    Vec3 pos;      // onde o jogador reaparece (em frente ao portal)
    float yaw = 0.0f;
};

// Estado de viagem do jogador entre mundos (vai para o save em extra["mundos"]).
class RealmTravel {
public:
    void reset(const std::string& mundoInicial);

    const std::string& current() const { return atual_; }
    void setCurrent(const std::string& id) { atual_ = id; }

    // Começa a travessia para `destino`. Falha se já estiver atravessando ou se
    // o destino for o mundo atual (a menos que `mesmoMundo`: viagem rápida
    // entre dois portais do mesmo mundo, só teleporta o jogador).
    bool begin(const std::string& destino, const RealmRules& regras, bool mesmoMundo = false);
    // Avança a travessia. Devolve Trocar uma vez (hora de carregar o destino) e
    // Terminou quando o clarão acaba.
    TravelStep update(float dt);
    TravelPhase phase() const { return fase_; }
    bool traveling() const { return fase_ != TravelPhase::Nenhuma; }
    const std::string& destination() const { return destino_; }
    // true na travessia que só teleporta dentro do mesmo mundo (viagem rápida). Não dá para
    // comparar destination() com current(): ao devolver Trocar, o mundo atual já é o destino.
    bool sameWorldTravel() const { return mesmoMundo_; }
    float phaseProgress() const;  // 0..1 dentro da fase atual
    // Opacidade do clarão/tela (0..1): sobe na saída, 1 no carregamento, desce na chegada.
    float overlay() const;

    // Retorno (portal de origem na cidade).
    const ReturnPoint& returnPoint() const { return retorno_; }
    void setReturnPoint(const ReturnPoint& r) { retorno_ = r; }
    void clearReturnPoint() { retorno_ = {}; }

    // Portais descobertos, por mundo ("eldoria:0"). true = novo.
    bool discover(const std::string& mundo, int portal);
    bool discovered(const std::string& mundo, int portal) const;
    const std::set<std::string>& discoveredPortals() const { return descobertos_; }

    // Mundos já visitados (o inicial conta assim que o jogo começa).
    bool markVisited(const std::string& mundo);
    bool visited(const std::string& mundo) const { return visitados_.count(mundo) > 0; }
    const std::set<std::string>& visitedRealms() const { return visitados_; }

    // Save: {"atual", "retorno": {...}, "portais": [...], "visitados": [...]}.
    Json toJson() const;
    // Nulo ou mundo desconhecido = mundo inicial, sem retorno (saves antigos).
    void fromJson(const Json& j, const RealmDatabase& db);

private:
    std::string atual_ = "nexo";
    std::string destino_;
    bool mesmoMundo_ = false;
    TravelPhase fase_ = TravelPhase::Nenhuma;
    float tempo_ = 0.0f;
    float durSaida_ = 0.7f, durCarregando_ = 1.1f, durChegada_ = 1.0f;
    ReturnPoint retorno_;
    std::set<std::string> descobertos_;
    std::set<std::string> visitados_;
};

// Índice do portal mais próximo de `p` dentro de `raio` (no plano XZ), ou -1.
int nearestPortal(const std::vector<Vec3>& portais, const Vec3& p, float raio);
// Ponto à frente do portal (lado +Z girado por yaw) para o jogador surgir e
// o yaw para ele olhar para longe do anel.
Vec3 arrivalPoint(const Vec3& portal, float yaw, float distancia);
float arrivalYaw(float portalYaw);

} // namespace warlock
