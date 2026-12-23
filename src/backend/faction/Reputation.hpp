#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

class QuestDatabase;
class QuestLog;

// [reputacao] Uma faixa de reputacao.json: vale de `min` até a faixa seguinte.
struct ReputationTier {
    int min = 0;
    std::string nome;
    std::string descricao;
};

// Regras de reputação (reputacao.json).
class ReputationDefs {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const std::vector<ReputationTier>& tiers() const { return faixas_; }
    const ReputationTier* tier(int valor) const;
    int inicial() const { return inicial_; }
    int inicialPropria() const { return inicialPropria_; }

private:
    std::vector<ReputationTier> faixas_;  // em ordem crescente de min
    int inicial_ = 0;
    int inicialPropria_ = 0;
};

// Reputação pessoal do jogador com cada facção, de -100 a 100. É separada das relações entre
// facções (FactionSystem), que decidem quem é hostil: a relação de um elfo com o Círculo Élfico
// é sempre máxima, mas a reputação dele depende do que ele fez.
class Reputation {
public:
    static constexpr int kMin = -100;
    static constexpr int kMax = 100;

    struct Change {
        std::string faccao;
        int delta = 0;
    };

    void bind(const ReputationDefs* defs) { defs_ = defs; }
    // Jogo novo: valores iniciais, com o bônus da facção do próprio jogador.
    void reset(const std::string& faccaoJogador);

    int value(const std::string& faccao) const;
    void adjust(const std::string& faccao, int delta);
    // Ganho de conversa: cada `origem` (opção de diálogo) conta uma vez só, senão repetir a mesma
    // fala daria reputação sem fim. Devolve false se já tinha contado.
    bool adjustOnce(const std::string& origem, const std::string& faccao, int delta);

    // O que mudou desde a última chamada, somado por facção (para avisar o jogador).
    std::vector<Change> takeChanges();

    // {"valores": {faccao: n}, "conversas": [origem, ...]}
    Json toJson() const;
    // Nulo (save de antes da reputação): recalcula pelas missões já concluídas.
    void fromJson(const Json& j, const std::string& faccaoJogador, const QuestDatabase& missoes, const QuestLog& diario);

private:
    const ReputationDefs* defs_ = nullptr;
    std::string propria_;
    std::map<std::string, int> valores_;
    std::set<std::string> conversas_;
    std::vector<Change> mudancas_;
};

} // namespace warlock
