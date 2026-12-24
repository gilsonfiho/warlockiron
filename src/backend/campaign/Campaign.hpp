#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "quest/Quest.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// [campanha] Motor da campanha (issue #85). Lógica pura, sem raylib.
// Os atos vêm de assets/data/campanha.json; as missões continuam no QuestLog e
// as flags de história são as mesmas dos diálogos e das missões. Aqui fica só
// "em que ponto da história o jogador está". Formato em docs/campanha.md.
// ---------------------------------------------------------------------------

struct ActDef {
    std::string id;
    std::string rotulo;  // "ATO I"
    std::string titulo;
    std::string resumo;
    std::string faixa;   // frase da faixa de transição
    std::vector<std::string> missoes;   // obrigatórias: todas concluídas
    std::vector<std::string> flags;     // avanco.flag: todas definidas
    std::vector<std::string> aoEntrar;  // flags definidas ao entrar no ato
    std::string proximo;                // "" = ato final
    std::string missaoInicial;          // começa sozinha ao entrar no ato ("" = nenhuma)
    bool pendente = false;              // conteúdo ainda não existe: nunca avança
    std::string avisoPendente;          // o que dizer ao jogador enquanto o ato não tem conteúdo
    std::string avisoConclusao;         // no ato final: o que dizer depois de concluído
};

// Prólogo mostrado antes do ato inicial: páginas de abertura, as da raça do jogador e as de fecho.
struct PrologueDef {
    std::string flag;    // definida ao terminar (ou pular): não mostra de novo
    std::string titulo;
    std::string dicaContinuar, dicaComecar, dicaPular;
    std::vector<std::string> abertura, fecho;
    std::map<std::string, std::vector<std::string>> racas;

    bool empty() const { return flag.empty(); }
    // Textos na ordem, com {jogador} trocado pelo nome.
    std::vector<std::string> pages(const std::string& raca, const std::string& jogador) const;
};

class CampaignDatabase {
public:
    // Confere a estrutura: ids únicos, ato inicial e seguintes existentes, sem ciclo,
    // sem ato solto e sem ato que avançaria sozinho. Com erro, a campanha fica vazia.
    bool loadFromFile(const std::string& path, std::vector<std::string>* errors = nullptr);
    bool loadFromJson(const Json& root, std::vector<std::string>* errors = nullptr);

    // Missões obrigatórias e iniciais precisam existir.
    bool validateQuests(const QuestDatabase& missoes, std::vector<std::string>* errors = nullptr) const;
    // Flags de avanço precisam ser definidas por alguém: `conhecidas` traz as dos
    // diálogos e das missões; as de ao_entrar entram sozinhas.
    bool validateFlags(const std::set<std::string>& conhecidas, std::vector<std::string>* errors = nullptr) const;

    // Toda raça jogável precisa do seu trecho de prólogo.
    bool validatePrologue(const std::vector<std::string>& racas, std::vector<std::string>* errors = nullptr) const;

    const PrologueDef& prologo() const { return prologo_; }
    // Ato sem seguinte (nullptr sem dados).
    const ActDef* finalAct() const;
    const ActDef* find(const std::string& id) const;
    const std::vector<ActDef>& all() const { return atos_; }
    const std::string& inicial() const { return inicial_; }
    bool empty() const { return atos_.empty(); }

private:
    std::vector<ActDef> atos_;
    std::string inicial_;
    PrologueDef prologo_;
};

struct CampaignEvent {
    enum class Tipo { NovoAto, CampanhaConcluida };
    Tipo tipo = Tipo::NovoAto;
    std::string ato;  // ato que começou, ou o ato final que terminou
};

// Finais vistos gravados no extra de um save (o jogo novo os leva adiante).
std::set<std::string> endingsInSave(const Json& extra);

// Máquina de estados: ato atual -> (condição cumprida) -> ato seguinte -> ... -> concluída.
class Campaign {
public:
    // `missoes` e `flags` precisam viver tanto quanto a campanha.
    void bind(const CampaignDatabase* db, const QuestLog* missoes, std::set<std::string>* flags);

    void begin();  // jogo novo: entra no ato inicial
    // Avança no máximo um ato, se a condição do atual estiver cumprida. true se avançou.
    bool update();
    // Vai direto a um ato e dá os anteriores por concluídos (depuração).
    bool jumpTo(const std::string& id);

    const ActDef* current() const;  // nullptr depois de concluída ou sem dados
    const std::vector<std::string>& completedActs() const { return concluidos_; }
    bool actCompleted(const std::string& id) const;
    bool finished() const { return concluida_; }
    // Ainda no ato inicial e sem a flag do prólogo.
    bool prologuePending() const;
    // Missão inicial do ato atual, se ainda puder começar ("" = nada a iniciar).
    std::string questToStart() const;
    // Missões obrigatórias e flags do ato, sem olhar `pendente`.
    bool conditionMet(const ActDef& ato) const;

    // Finais já vistos (o catálogo de finais vem na #89).
    void unlockEnding(const std::string& id);
    const std::set<std::string>& endings() const { return finais_; }

    std::vector<CampaignEvent> takeEvents();

    // {"ato": id, "concluidos": [id], "concluida": bool, "finais": [id]}
    Json toJson() const;
    // Nulo ou sem o ato atual (saves antigos) = começa no ato inicial, com a faixa.
    // Ato que saiu dos dados = primeiro ato ainda não concluído. Carregue as flags antes.
    void fromJson(const Json& j);

private:
    void clear();
    void enter(const ActDef& ato);
    void applyEntryFlags(const ActDef& ato);

    const CampaignDatabase* db_ = nullptr;
    const QuestLog* missoes_ = nullptr;
    std::set<std::string>* flags_ = nullptr;
    std::string ato_;
    std::vector<std::string> concluidos_;
    bool concluida_ = false;
    std::set<std::string> finais_;
    std::vector<CampaignEvent> eventos_;
};

} // namespace warlock
