#pragma once

#include <map>
#include <string>
#include <vector>

#include "arcano/ArcanoLayout.hpp"
#include "core/Math.hpp"
#include "data/Json.hpp"
#include "realm/Realm.hpp"

namespace warlock {

// [portais] Portais como mecânica (#46): estado de cada portal (estável,
// instável, selado), descoberta, custo e viagem rápida entre portais já
// descobertos. Só dados e regras, sem raylib. A rede é reutilizável: a
// issue de fendas (#47) cria e consulta portais por esta mesma API.
enum class PortalState { Estavel, Instavel, Selado };

const char* portalStateId(PortalState s);
bool portalStateFromId(const std::string& id, PortalState& out);

struct PortalStateDef {
    PortalState estado = PortalState::Estavel;
    std::string rotulo;
    std::string cor;        // "#rrggbb" que tinge o portal; vazio = cores originais
    float pulso = 0.0f;     // 0..1: quanto o brilho tremula (instabilidade)
    bool teleporte = true;  // serve de origem e destino da viagem rápida
    bool atravessa = true;  // leva ao mundo ligado (o selado não leva)
};

struct PortalRules {
    float raioDescoberta = 14.0f;   // m: chegar perto de um portal o descobre
    float raioSom = 14.0f;          // m: zumbido dos portais instáveis
    float custoBase = 8.0f;         // energia de qualquer viagem rápida
    float custoPorMetro = 0.03f;    // energia a mais por metro (no mesmo mundo)
    float custoEntreMundos = 25.0f; // energia da viagem rápida entre mundos
    float custoMaximo = 60.0f;      // teto do custo
    float custoInstavel = 10.0f;    // energia para atravessar um portal instável
};

struct PortalWorldRule {
    int estaveisMinimos = 1;          // os primeiros N portais são sempre estáveis
    float chanceInstavel = 0.0f;      // sorteio por seed para os demais
    float chanceSelado = 0.0f;
    std::map<int, PortalState> fixos; // índice -> estado, sobrepõe o sorteio
    std::map<int, std::string> nomes; // índice -> nome (senão "Portal de <distrito>")
};

struct PortalSounds {
    std::string descoberta = "nivel";
    std::string atravessar = "renascer";
    std::string instavel = "choque";
    std::string negado = "dialogo_fechar";
    std::string menu = "dialogo_abrir";
};

struct PortalTexts {
    std::string descoberta = "Portal descoberto";
    std::string promptSelado = "Portal selado";
    std::string menuTitulo = "Portais conhecidos";
    std::string menuAtravessar = "Atravessar para %s";
    std::string menuDica = "W/S escolhem   E confirma   Esc cancela";
    std::string semEnergia = "Sem energia";
    std::string origemInstavel = "Portal instável: só atravessa para o mundo ligado";
    std::string selado = "O portal está selado";
    std::string gasto = "Energia -%d";
};

class PortalDefs {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const PortalRules& rules() const { return regras_; }
    const PortalSounds& sounds() const { return sons_; }
    const PortalTexts& texts() const { return textos_; }
    const PortalStateDef& state(PortalState s) const { return estados_[static_cast<size_t>(s)]; }
    const PortalWorldRule& worldRule(const std::string& mundo) const;

    // Estado do portal `indice` do mundo, igual para o mesmo seed (sem estado
    // no save: o sorteio é refeito do seed).
    PortalState stateFor(const std::string& mundo, int indice, uint64_t seed) const;

private:
    PortalRules regras_;
    PortalSounds sons_;
    PortalTexts textos_;
    PortalStateDef estados_[3];
    std::map<std::string, PortalWorldRule> mundos_;
    PortalWorldRule padrao_;
};

struct PortalInfo {
    std::string id;       // "mundo:indice", a mesma chave de RealmTravel::discover
    std::string mundo;
    int indice = 0;
    std::string nome;
    std::string distrito; // nome do distrito/região
    Vec3 pos;
    float yaw = 0.0f;
    PortalState estado = PortalState::Estavel;
};

std::string portalId(const std::string& mundo, int indice);

// Monta a lista de portais de um mundo a partir da camada arcana. `distritos`
// indexa Portal::distrito (nomes de exibição).
std::vector<PortalInfo> buildPortalInfos(const PortalDefs& defs, const std::string& mundo, uint64_t seed,
                                         const std::vector<Portal>& portais,
                                         const std::vector<std::string>& distritos);

// Aplica cor e tremor do estado no desenho do portal (Portal::instavel/selado).
void applyPortalLook(const PortalDefs& defs, const PortalInfo& info, Portal& visual);

// Todos os portais conhecidos do jogo, por mundo.
class PortalNetwork {
public:
    void clear() { mundos_.clear(); }
    void setRealm(const std::string& mundo, std::vector<PortalInfo> portais);
    bool hasRealm(const std::string& mundo) const { return mundos_.count(mundo) > 0; }
    const std::vector<PortalInfo>& realm(const std::string& mundo) const;
    const PortalInfo* find(const std::string& id) const;
    const PortalInfo* find(const std::string& mundo, int indice) const;
    std::vector<const PortalInfo*> all() const;

private:
    std::map<std::string, std::vector<PortalInfo>> mundos_;
};

enum class TravelCheck {
    Ok,
    SemOrigem,         // portal de origem desconhecido
    OrigemInstavel,    // instável ou selado não faz viagem rápida
    OrigemSelado,
    DestinoDesconhecido,
    DestinoNaoDescoberto,
    DestinoInstavel,   // só estável é destino
    DestinoSelado,
    MesmoPortal,
    SemEnergia,
};

// Energia da viagem rápida entre dois portais (0 se for o mesmo portal).
float travelCost(const PortalDefs& defs, const PortalInfo& de, const PortalInfo& para);
// Energia para atravessar `origem` até o mundo ligado (grátis se estável).
float crossCost(const PortalDefs& defs, const PortalInfo& origem);
// O portal leva ao mundo ligado? (selado não)
bool canCross(const PortalDefs& defs, const PortalInfo& origem);

TravelCheck checkFastTravel(const PortalDefs& defs, const PortalNetwork& rede, const RealmTravel& viagem,
                            const std::string& origemId, const std::string& destinoId, float energia);

struct TravelOption {
    const PortalInfo* destino = nullptr;
    float custo = 0.0f;
    TravelCheck estado = TravelCheck::Ok;
};
// Destinos descobertos a partir de `origemId`, mais perto primeiro dentro do
// mundo atual e depois os dos outros mundos. Inclui os que faltam energia.
std::vector<TravelOption> fastTravelOptions(const PortalDefs& defs, const PortalNetwork& rede,
                                            const RealmTravel& viagem, const std::string& origemId, float energia);

const char* travelCheckText(const PortalTexts& t, TravelCheck c);

} // namespace warlock
