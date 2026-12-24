#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "progression/Progression.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// [missoes] Sistema de missões (issue #9). Lógica pura, sem raylib.
// Missões vêm de assets/data/missoes/*.json (um arquivo ou {"missoes": [...]});
// todo texto narrativo fica nos JSON. Formato documentado no README
// ("Como adicionar missões").
// ---------------------------------------------------------------------------

enum class ObjectiveType { Falar, Matar, Coletar, Entregar, Chegar, Abrir, Portal };
enum class QuestStatus { NaoIniciada, Ativa, Concluida, Falha };

const char* questStatusName(QuestStatus s);  // "nao_iniciada" | "ativa" | "concluida" | "falha"

// Um passo da missão.
//   falar:    {"tipo": "falar", "alvo": "<npc>"}
//   matar:    {"tipo": "matar", "alvo": "<mob>", "quantidade": 3}
//   coletar:  {"tipo": "coletar", "alvo": "<item>", "quantidade": 2}   (conta a mochila)
//   entregar: {"tipo": "entregar", "alvo": "<item>", "quantidade": 1, "npc": "<npc>"}  (consome ao falar)
//   chegar:   {"tipo": "chegar", "alvo": "<distrito ou área de areas.json>"} ou {"tipo": "chegar", "posicao": [x, z], "raio": 6}
//   abrir:    {"tipo": "abrir", "alvo": "inventario" | "glossario" | "diario"}
//   portal:   {"tipo": "portal", "alvo": "<distrito>", "raio": 8}   (sem alvo = qualquer portal)

// Faixa mostrada quando o objetivo é cumprido (um momento da história). Vazia = só o aviso comum.
struct QuestScene {
    std::string rotulo, titulo, texto;
    bool empty() const { return titulo.empty(); }
};

struct QuestObjective {
    ObjectiveType tipo = ObjectiveType::Falar;
    std::string alvo;
    std::string npc;  // entregar: quem recebe
    int quantidade = 1;
    std::string descricao;  // texto do diário (vem do JSON)
    bool temPosicao = false;
    float x = 0.0f, z = 0.0f, raio = 6.0f;
    bool opcional = false;  // não conta para concluir
    QuestScene cena;
};

// Condições de gatilho. Todas precisam valer. Dá para estender com novos campos
// sem mexer nas missões antigas.
struct QuestReputation {
    std::string faccao;
    int min = 0;
};
struct QuestRequirements {
    int nivelMin = 0;
    std::vector<QuestReputation> reputacao;   // reputação mínima do jogador, por facção
    std::vector<std::string> flags;           // todas definidas
    std::vector<std::string> semFlags;        // nenhuma definida
    std::vector<std::string> concluidas;      // missões que precisam estar concluídas
};

struct QuestItemReward {
    std::string item;
    int quantidade = 1;
};
struct QuestRelationReward {
    std::string faccao;
    int valor = 0;
};
struct QuestReward {
    int64_t xp = -1;  // -1 = fórmula de progressao.json para o tipo da missão
    std::vector<QuestItemReward> itens;
    std::vector<std::string> flags;           // definidas ao concluir
    std::vector<QuestRelationReward> relacoes;
};

struct QuestDef {
    std::string id;
    std::string titulo;
    std::string descricao;
    std::string distrito;       // distrito da missão (agrupa no diário)
    MissionKind tipo = MissionKind::Secundaria;
    bool sequencial = true;     // objetivos em ordem; false = em qualquer ordem
    std::string entrega;        // NPC que recebe a conclusão ("" = conclui sozinha ao fim dos objetivos)
    std::string textoConclusao; // aparece no diário depois de concluída
    QuestRequirements requisitos;
    std::vector<QuestObjective> objetivos;
    QuestReward recompensa;
    std::vector<std::string> aoIniciar;    // flags definidas ao iniciar
    std::vector<std::string> falhaSeFlag;  // falha se qualquer destas flags aparecer
    std::vector<std::string> aoFalhar;     // flags definidas ao falhar
};

class QuestDatabase {
public:
    bool loadDirectory(const std::string& dir, std::vector<std::string>* errors = nullptr);
    bool loadFile(const std::string& path, std::vector<std::string>* errors = nullptr);
    bool loadFromJson(const Json& root, std::vector<std::string>* errors = nullptr, const std::string& origem = "");

    const QuestDef* find(const std::string& id) const;
    const std::vector<QuestDef>& all() const { return missoes_; }
    // Flags que alguma missão define (ao iniciar, concluir ou falhar).
    std::set<std::string> definedFlags() const;
    size_t size() const { return missoes_.size(); }
    void clear() { missoes_.clear(); }

private:
    std::vector<QuestDef> missoes_;
};

// Estado de uma missão no save.
struct QuestState {
    QuestStatus status = QuestStatus::NaoIniciada;
    std::vector<int> progresso;  // um contador por objetivo
};

// O que mudou, para a interface avisar o jogador.
struct QuestEvent {
    enum class Tipo { Iniciada, Progresso, ObjetivoCompleto, ProntaParaEntrega, Concluida, Falhou };
    Tipo tipo = Tipo::Iniciada;
    std::string missao;
    int objetivo = -1;
};

// Recompensa a aplicar pelo jogo (XP, itens e relações; as flags o log já define).
struct QuestPayout {
    std::string missao;
    std::string titulo;
    MissionKind tipo = MissionKind::Secundaria;
    QuestReward recompensa;
};

// Ligações com o resto do jogo. Todas opcionais: sem elas, o requisito/objetivo
// correspondente fica como "sem dados" (nível 1, mochila vazia).
struct QuestEnv {
    std::set<std::string>* flags = nullptr;
    std::function<int()> nivel;
    std::function<int(const std::string&)> contarItem;
    std::function<int(const std::string&, int)> removerItem;  // devolve quantos removeu
    // Há um portal a até `raio` m do jogador? distrito vazio = qualquer um.
    std::function<bool(const std::string& distrito, float raio)> portalPerto;
    std::function<bool(const std::string& area)> naArea;             // [areas] o jogador está dentro da área?
    std::function<int(const std::string& faccao)> reputacao;         // [reputacao] sem ela, 0
};

class QuestLog {
public:
    void bind(const QuestDatabase* db) { db_ = db; }
    void setEnv(QuestEnv env) { env_ = std::move(env); }
    void clear();

    QuestStatus status(const std::string& id) const;
    const QuestState* state(const std::string& id) const;
    // Requisitos cumpridos e ainda não iniciada.
    bool available(const std::string& id) const;
    bool requirementsMet(const QuestDef& def) const;
    bool active(const std::string& id) const { return status(id) == QuestStatus::Ativa; }
    bool completed(const std::string& id) const { return status(id) == QuestStatus::Concluida; }
    bool failed(const std::string& id) const { return status(id) == QuestStatus::Falha; }
    // Ativa com todos os objetivos obrigatórios prontos, esperando a entrega.
    bool ready(const std::string& id) const;
    // Quem oferece as missões é o diálogo (ação "iniciar_missao"); estas listas servem à
    // interface, a testes e a ferramentas.
    std::vector<std::string> availableIds() const;
    std::vector<std::string> activeIds() const;

    // --- transições ---
    bool start(const std::string& id);
    // Conclui uma missão pronta (entrega ao NPC). Devolve false se não estiver pronta.
    bool complete(const std::string& id);
    bool fail(const std::string& id);

    // --- gatilhos do jogo ---
    void onTalk(const std::string& npcId);         // falar e entregar
    void onKill(const std::string& mobId);         // matar
    void onOpen(const std::string& tela);          // abrir (inventario, glossario, diario)
    // Chamado de tempos em tempos: coletar (mochila), chegar (distrito/posição), portal e falhas por flag.
    void refresh(const std::string& distritoId, float x, float z);

    std::vector<QuestEvent> takeEvents();
    std::vector<QuestPayout> takePayouts();

    // Objetivos que aceitam progresso agora (sequencial: só o primeiro pendente).
    std::vector<int> currentObjectives(const std::string& id) const;
    // Missão acompanhada no HUD ("" = nenhuma). Padrão: a última iniciada.
    const std::string& tracked() const { return rastreada_; }
    void track(const std::string& id);

    // {"estados": {id: {"status": "ativa", "progresso": [..]}}, "rastreada": id}
    Json toJson() const;
    void fromJson(const Json& j);

private:
    QuestState& ensure(const QuestDef& def);
    bool objectiveDone(const QuestDef& def, const QuestState& st, size_t i) const;
    bool allDone(const QuestDef& def, const QuestState& st) const;
    // Roda `f` sobre o estado e gera os eventos do que mudou (progresso, objetivo
    // completo, pronta para entrega, conclusão automática).
    void apply(const QuestDef& def, QuestState& st, const std::function<void(QuestState&)>& f);
    void finish(const QuestDef& def, QuestState& st);
    void setFlags(const std::vector<std::string>& fs);

    const QuestDatabase* db_ = nullptr;
    QuestEnv env_;
    std::map<std::string, QuestState> estados_;
    std::string rastreada_;
    std::vector<QuestEvent> eventos_;
    std::vector<QuestPayout> pagamentos_;
};

const char* objectiveTypeName(ObjectiveType t);

} // namespace warlock
