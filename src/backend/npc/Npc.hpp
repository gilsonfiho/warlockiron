#pragma once

#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"
#include "entity/Entity.hpp"
#include "faction/Faction.hpp"

namespace warlock {

enum class NpcBehavior { Parado, Vagando, Patrulha };

const char* behaviorName(NpcBehavior b);
bool parseBehavior(const std::string& s, NpcBehavior& out);

// Falas curtas (balão acima da cabeça) quando o jogador chega perto,
// escolhidas pela atitude da facção do NPC em relação à do jogador.
struct NpcBarks {
    std::string amigavel;
    std::string neutro;
    std::string hostil;

    const std::string& para(Attitude a) const;
};

// Definição de um NPC, lida de assets/data/npcs.json.
struct NpcDef {
    std::string id;
    std::string nome;
    std::string raca;
    std::string modelo;      // opcional: .glb que substitui o modelo da raça (relativo a assets/)
    std::string faccao;      // vazio = facção padrão da raça
    std::string distrito;    // centro_neon | zona_industrial | bosque_sintetico
    std::string mundo = "nexo";  // [eldoria] mundo onde o NPC vive (mundos.json)
    std::string descricao;   // personalidade (para quem escreve o roteiro)
    std::string roupa;       // [roupas] id de um conjunto para vestir; "nenhuma" = sem roupa; vazio = padrão da raça (vestes_npc)
    std::string aura;        // [arcano] "arcana" liga a aura mágica, "nenhuma" desliga, vazio = pela raça
    NpcBehavior comportamento = NpcBehavior::Parado;

    bool temPosicao = false; // posição absoluta; senão o Game escolhe no distrito
    Vec3 posicao;
    float yaw = 0.0f;        // direção de descanso (radianos)
    // [eldoria] Nasce em volta de uma estrutura do distrito (id do modelo, ex. "vd_tavern_blue"),
    // a distMin..distMax m da borda. `perto_indice` escolhe qual delas quando há várias.
    std::string pertoDe;
    int pertoIndice = 0;
    float pertoMin = 1.5f;
    float pertoMax = 4.0f;
    // [interiores] Dentro de um prédio (interiores.json): atrás do balcão ou no ponto com este id.
    std::string interior;
    std::string ponto;

    // Comportamentos
    float raioVagar = 6.0f;              // vagando: distância máxima da origem
    float esperaMin = 2.0f;              // vagando/patrulha: pausa em cada ponto (s)
    float esperaMax = 5.0f;
    std::vector<Vec3> patrulha;          // patrulha: pontos relativos à origem
    bool patrulhaVaiEVolta = false;      // false = loop (A B C A B C), true = A B C B A
    float ritmo = 0.5f;                  // fração da velocidade de caminhada (0..1)

    // Olhar para o jogador (modificador de qualquer comportamento)
    bool olharJogador = true;
    float distanciaOlhar = 4.0f;

    // Conversa
    std::string dialogo;        // id do diálogo
    std::string dialogoHostil;  // opcional: usado quando a atitude é hostil
    NpcBarks falas;

    // [mobs] Mob do mundo aberto: sempre hostil ao jogador, sem conversa.
    bool implacavel = false;     // [chefe] nunca desiste da briga
    bool mob = false;
    bool agressivo = true;       // false: só revida quando apanha
    float raioAgressao = 0.0f;   // m; 0 = raio_agressao de combate.json
    bool externo = false;        // [fauna] a IA é de outro sistema (FaunaSystem); o NpcSystem não manda no corpo
};

class NpcDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const NpcDef* find(const std::string& id) const;
    const std::vector<NpcDef>& all() const { return npcs_; }
    size_t size() const { return npcs_.size(); }

private:
    std::vector<NpcDef> npcs_;
};

// Estado de um NPC vivo no mundo (ligado a uma Entity pelo id).
struct NpcState {
    EntityId entity = kInvalidEntity;
    NpcDef def;              // cópia: o estado não depende da vida do banco
    Vec3 origem;             // onde nasceu (centro do vagar / base da patrulha)

    // IA
    Vec3 alvo;
    bool temAlvo = false;
    float espera = 0.0f;     // segundos parado antes do próximo ponto
    int waypoint = 0;
    int sentido = 1;         // patrulha vai-e-volta
    float tempoPreso = 0.0f;
    int pontosDescartados = 0;  // quantas vezes desistiu de um ponto por colisão

    // Jogador e conversa
    bool emDialogo = false;
    bool olhandoJogador = false;
    bool jogadorPerto = false;
    Attitude atitude = Attitude::Neutro;  // atualizada a cada passo

    // [combate] IA hostil: persegue e ataca o jogador; depois volta para a origem.
    bool emCombate = false;
    bool voltando = false;

    // Balão de fala
    std::string fala;
    float falaTempo = 0.0f;
    float falaRecarga = 0.0f;
};

} // namespace warlock
