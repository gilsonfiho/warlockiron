#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "charclass/CharacterClass.hpp"
#include "data/Json.hpp"
#include "race/Race.hpp"

namespace warlock {

struct Entity;
struct GameData;

// Nível e XP de um personagem (issue #18). Lógica pura, sem raylib.
// xp é o acumulado dentro do nível atual (zera a cada subida).
struct Progress {
    int nivel = 1;
    int64_t xp = 0;
    int pontosLivres = 0;    // pontos de atributo ainda não distribuídos
    Attributes gastos{0, 0, 0, 0, 0, 0};   // pontos distribuídos pelo jogador
    Attributes racial{0, 0, 0, 0, 0, 0};   // ganho automático da raça
    // [habilidades] id em cada tecla (#148). Vazia = teclas padrão; "" = tecla esvaziada pelo jogador.
    std::vector<std::string> habilidadesEquipadas;
    // [arvore] graus das passivas da classe (#149). Ler por SkillTree::grades, que ignora o que não vale mais.
    std::map<std::string, int> grausHabilidades;
};

// Algo que um nível libera (habilidade, título...). As habilidades em si
// moram na issue de habilidades; aqui só o id e o nome para avisar o jogador.
struct LevelUnlock {
    int nivel = 0;
    std::string tipo;
    std::string id;
    std::string nome;
};

enum class MissionKind { Principal, Secundaria };
enum class DiscoveryKind { Distrito, Local };

// Resultado de um ganho de XP: quanto entrou e quantos níveis subiu.
struct XpGain {
    int64_t xpAplicado = 0;
    int nivelAnterior = 1;
    int nivelNovo = 1;
    int pontosGanhos = 0;
    std::vector<LevelUnlock> desbloqueios;
    int niveisGanhos() const { return nivelNovo - nivelAnterior; }
};

// Ritmo médio usado para estimar quanto tempo leva do nível 1 ao máximo.
struct PacingAssumptions {
    float abatesPorMinuto = 2.5f;
    float minutosPorSecundaria = 12.0f;
    float minutosPorPrincipal = 45.0f;
};

// Regras carregadas de assets/data/progressao.json.
class ProgressionDef {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    int nivelMaximo() const { return nivelMax_; }
    // XP para ir de `nivel` ao próximo (0 no nível máximo).
    int64_t xpParaProximo(int nivel) const;
    // XP total acumulado do nível 1 até chegar em `nivel`.
    int64_t xpTotalAte(int nivel) const;

    // Fontes de XP.
    int64_t xpAbate(int nivelMob, int nivelJogador) const;
    float multiplicadorAbate(int nivelMob, int nivelJogador) const;
    int64_t xpMissao(MissionKind tipo, int nivelJogador) const;
    int64_t xpDescoberta(DiscoveryKind tipo, int nivelJogador) const;

    float vidaPorNivel() const { return vidaPorNivel_; }
    float energiaPorNivel() const { return energiaPorNivel_; }
    int pontosPorNivel() const { return pontosPorNivel_; }

    // Atributo que a raça ganha automaticamente ao chegar em `nivel` ("" = nenhum).
    std::string atributoRacial(const std::string& racaId, int nivel) const;
    std::vector<LevelUnlock> desbloqueiosNoNivel(int nivel) const;
    const std::vector<LevelUnlock>& desbloqueios() const { return desbloqueios_; }

    const PacingAssumptions& ritmo() const { return ritmo_; }
    // Minutos estimados do nível 1 ao máximo com o ritmo de `ritmo()`.
    double minutosAteMaximo() const;
    // Minutos estimados para passar de `nivel` ao próximo.
    double minutosNoNivel(int nivel) const;

    bool empty() const { return nivelMax_ <= 1; }

private:
    struct Linear {
        float base = 0.0f;
        float porNivel = 0.0f;
        int64_t valor(int nivel) const;
    };

    int nivelMax_ = 1;
    float curvaBase_ = 150.0f;
    float curvaExpoente_ = 1.5f;
    int arredondar_ = 10;
    float vidaPorNivel_ = 0.0f;
    float energiaPorNivel_ = 0.0f;
    int pontosPorNivel_ = 0;
    int racialACada_ = 0;
    std::map<std::string, std::vector<std::string>> ciclos_;
    float abateBase_ = 20.0f;
    float abatePorNivel_ = 8.0f;
    float bonusAcima_ = 0.1f;
    float multMax_ = 1.5f;
    float penalidadeAbaixo_ = 0.15f;
    float multMin_ = 0.1f;
    int semXpAbaixo_ = 8;
    Linear missaoPrincipal_, missaoSecundaria_, descobertaDistrito_, descobertaLocal_;
    std::vector<LevelUnlock> desbloqueios_;
    PacingAssumptions ritmo_;
};

// Soma XP, sobe quantos níveis couberem (aplica ganho racial e pontos) e
// trava no nível máximo (o excedente é descartado).
XpGain addXp(Progress& p, int64_t quantidade, const ProgressionDef& def, const std::string& racaId);

// Distribui um ponto livre no atributo (nome como em racas.json). false se
// não houver ponto ou o nome for inválido.
bool spendAttributePoint(Progress& p, const std::string& atributo);

// [classes] Classe do personagem já com o nível aplicado (ver classTraits). Vazio = sem classe.
struct ClassTraits {
    const ClassDef* def = nullptr;
    Attributes atributos{0, 0, 0, 0, 0, 0};  // ajuste fixo + crescimento até o nível atual
    float vida = 0.0f;     // [arvore] passivas evoluídas (#149)
    float energia = 0.0f;
};
ClassTraits classTraits(const ClassRegistry& classes, const std::string& racaId, const std::string& classeId, int nivel);
ClassTraits classTraits(const ClassRegistry& classes, const Entity& e);
// Com a vida e a energia da árvore de habilidades: a que vale para a ficha do jogador.
ClassTraits classTraits(const GameData& data, const Entity& e);

// Atributos finais: raça + classe + ganho racial + pontos distribuídos (nunca abaixo de 0).
Attributes effectiveAttributes(const RaceDef& race, const ClassTraits& classe, const Progress& p);
// Ficha final com o nível: atributos efetivos, ajustes da classe e bônus de vida/energia por nível.
DerivedStats computeStats(const RaceDef& race, const ClassTraits& classe, const Progress& p, const ProgressionDef& def);

// Recalcula vidaMax/energiaMax (e velocidade) da entidade a partir do
// progresso. Com `restaurar`, enche vida e energia (subida de nível);
// senão mantém a proporção atual.
void applyProgressionStats(Entity& e, const RaceDef& race, const ClassTraits& classe, const ProgressionDef& def, bool restaurar);

Json progressToJson(const Progress& p);
Progress progressFromJson(const Json& j);

} // namespace warlock
