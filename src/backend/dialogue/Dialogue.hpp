#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "faction/Faction.hpp"
#include "faction/Reputation.hpp"
#include "quest/Quest.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// Árvores de diálogo carregadas de assets/data/dialogos/*.json.
// Formato completo documentado no README ("Como adicionar NPCs e diálogos").
// ---------------------------------------------------------------------------

// Condição de uma opção ou de uma entrada. Todas as condições de uma lista
// precisam ser verdadeiras.
//   {"raca_jogador": "orc"}            ou lista: {"raca_jogador": ["orc", "anao"]}
//   {"raca_jogador_nao": "elfo"}
//   {"faccao_jogador": "cla_forja"}
//   {"atitude": "hostil"}              hostil | neutro | amigavel (lista também vale)
//   {"atitude_faccao": {"faccao": "circulo_elfico", "atitude": "hostil"}}   atitude de outra facção
//   {"flag": "ajudou_brokk"}           flag definida
//   {"sem_flag": "ajudou_brokk"}       flag não definida
//   [missoes] {"missao_disponivel": "id"}  requisitos cumpridos e ainda não iniciada
//             {"missao_ativa": "id"}       em andamento (inclui as prontas para entrega)
//             {"missao_pronta": "id"}      objetivos feitos, esperando a entrega
//             {"missao_concluida": "id"}   {"missao_falha": "id"}
//   {"reputacao": {"faccao": "conselho_neon", "min": 20, "max": 60}}   min e/ou max, inclusivos
struct DialogueCondition {
    enum class Tipo { RacaJogador, RacaJogadorNao, FaccaoJogador, Atitude, AtitudeFaccao, Flag, SemFlag,
                      MissaoDisponivel, MissaoAtiva, MissaoPronta, MissaoConcluida, MissaoFalha, Reputacao };
    Tipo tipo = Tipo::Flag;
    std::vector<std::string> valores;
    std::string faccao;  // só em atitude_faccao e reputacao
    int min = Reputation::kMin;  // só em reputacao
    int max = Reputation::kMax;
};

// Ação executada ao escolher uma opção (ou ao entrar num nó).
//   {"ajustar_relacao": 10}                               facção do NPC x facção do jogador
//   {"ajustar_relacao": {"faccao": "rede_ia", "valor": -5}}   a reputação do jogador muda junto,
//                                                         uma vez só por opção
//   {"definir_flag": "ajudou_brokk"}
//   {"remover_flag": "ajudou_brokk"}
//   [missoes] {"iniciar_missao": "id"}   oferece/inicia (só se disponível)
//             {"concluir_missao": "id"}  entrega: conclui se estiver pronta (paga a recompensa)
//             {"falhar_missao": "id"}
struct DialogueAction {
    enum class Tipo { AjustarRelacao, DefinirFlag, RemoverFlag, IniciarMissao, ConcluirMissao, FalharMissao };
    Tipo tipo = Tipo::DefinirFlag;
    std::string alvo;  // facção (vazia = a do NPC) ou nome da flag
    int valor = 0;
};

struct DialogueOption {
    std::string texto;
    std::string proximo;  // id do nó seguinte; vazio = encerra a conversa
    std::vector<DialogueCondition> condicoes;
    std::vector<DialogueAction> acoes;
};

struct DialogueNode {
    std::string id;
    std::string falante;  // vazio = o NPC; "jogador" = o jogador; outro texto = nome livre
    std::string texto;
    std::vector<DialogueAction> acoes;  // executadas ao entrar no nó
    std::vector<DialogueOption> opcoes; // vazio = nó final (só "Encerrar")
};

// Ponto de entrada alternativo: o primeiro cujas condições passarem vence.
struct DialogueEntry {
    std::string no;
    std::vector<DialogueCondition> condicoes;
};

struct DialogueDef {
    std::string id;
    std::string inicio;
    std::vector<DialogueEntry> entradas;
    std::map<std::string, DialogueNode> nos;

    const DialogueNode* node(const std::string& nodeId) const;
};

// Quem está conversando com quem. Tudo que as condições e as ações precisam.
struct DialogueContext {
    FactionSystem* faccoes = nullptr;          // ações de relação (opcional)
    std::set<std::string>* flags = nullptr;    // flags do jogo (opcional)
    QuestLog* missoes = nullptr;               // [missoes] diário de missões (opcional)
    Reputation* reputacao = nullptr;           // [reputacao] do jogador (opcional)
    std::string origem;                        // "dialogo:nó:opção" da ação em curso
    std::string nomeJogador;
    std::string racaJogador;
    std::string faccaoJogador;
    std::string nomeNpc;
    std::string racaNpc;
    std::string faccaoNpc;

    Attitude atitude() const;                            // facção do NPC x facção do jogador
    Attitude atitude(const std::string& faccao) const;   // qualquer facção x facção do jogador
};

bool checkCondition(const DialogueCondition& c, const DialogueContext& ctx);
bool checkConditions(const std::vector<DialogueCondition>& cs, const DialogueContext& ctx);
void applyAction(const DialogueAction& a, DialogueContext& ctx);

// Converte "hostil" / "neutro" / "amigavel" (com ou sem acento) em Attitude.
bool parseAttitude(const std::string& s, Attitude& out);

class DialogueRegistry {
public:
    // Carrega todos os .json da pasta (um diálogo por arquivo ou
    // {"dialogos": [...]}). Erros de um arquivo não impedem os outros.
    bool loadDirectory(const std::string& dirPath, std::vector<std::string>* errors = nullptr);
    bool loadFile(const std::string& path, std::vector<std::string>* errors = nullptr);
    // Aceita um diálogo único ou {"dialogos": [...]}. Diálogos inválidos
    // (nó inexistente, início ausente) são descartados e reportados.
    bool loadFromJson(const Json& root, std::vector<std::string>* errors = nullptr,
                      const std::string& origem = "");

    const DialogueDef* find(const std::string& id) const;
    size_t size() const { return dialogos_.size(); }
    // Flags que algum diálogo define (ações dos nós e das opções).
    std::set<std::string> definedFlags() const;
    void clear() { dialogos_.clear(); }

private:
    std::map<std::string, DialogueDef> dialogos_;
};

// Uma conversa em andamento. As opções já vêm filtradas pelas condições.
class DialogueSession {
public:
    struct VisibleOption {
        std::string texto;
        size_t indice;  // índice da opção dentro do nó
    };

    // Começa no primeiro ponto de entrada cujas condições passarem (ou em
    // "inicio"). O contexto é copiado; os ponteiros dele precisam viver
    // até o fim da conversa.
    bool start(const DialogueDef& def, const DialogueContext& ctx);
    void end();

    bool active() const { return def_ != nullptr && node_ != nullptr; }
    const DialogueNode* node() const { return node_; }
    const DialogueDef* def() const { return def_; }
    const DialogueContext& context() const { return ctx_; }

    // Nome de quem fala no nó atual e texto já com {jogador}/{npc} trocados.
    std::string falante() const;
    std::string texto() const;
    bool falaDoJogador() const;
    const std::vector<VisibleOption>& opcoes() const { return visiveis_; }

    // Escolhe a i-ésima opção visível. Executa as ações e avança; se a opção
    // não tiver próximo nó, a conversa acaba. Retorna false se i for inválido.
    bool escolher(size_t i);

private:
    void enter(const std::string& nodeId);
    void refreshOptions();
    std::string substitute(const std::string& s) const;

    const DialogueDef* def_ = nullptr;
    const DialogueNode* node_ = nullptr;
    DialogueContext ctx_;
    std::vector<VisibleOption> visiveis_;
};

} // namespace warlock
