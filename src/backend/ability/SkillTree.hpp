#pragma once

#include <map>
#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "data/Json.hpp"

namespace warlock {

class ClassRegistry;
struct Entity;
struct GameData;

// [arvore] Árvore de habilidades de cada classe (issue #149), de assets/data/arvores.json.
// O nó não tem id próprio: é o da habilidade (habilidades.json), que também dá o nível em que ele
// libera e o efeito. Ativas liberam só pelo nível; passivas evoluem com pontos, grau a grau.
struct SkillNode {
    std::string habilidade;
    int ramo = 0;    // passivas: índice em SkillTreeDef::ramos
    int graus = 1;   // máximo de graus da passiva
    std::vector<std::string> requer;  // passivas que precisam vir antes
};

struct SkillTreeDef {
    std::string classe;
    std::vector<std::string> ramos;
    std::vector<SkillNode> nos;  // quem é requisito vem antes de quem o pede

    const SkillNode* find(const std::string& habilidade) const;
};

struct SkillTreeRules {
    int pontosPorNivel = 1;
    int grausParaAvancar = 2;  // graus que um requisito precisa ter (ou todos, se tiver menos)
};

using SkillGrades = std::map<std::string, int>;

class SkillTreeDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    // Confere contra classes e habilidades: toda classe com árvore, e nela cada habilidade da classe
    // uma vez, com requisitos que existem e vêm antes.
    bool validate(const ClassRegistry& classes, const AbilityDatabase& habilidades,
                  std::vector<std::string>* errors = nullptr) const;

    const SkillTreeRules& regras() const { return regras_; }
    const std::vector<SkillTreeDef>& all() const { return arvores_; }
    const SkillTreeDef* find(const std::string& classe) const;
    int pontosGanhos(int nivel) const;
    // Graus que o requisito precisa ter para liberar quem depende dele.
    int grausExigidos(const SkillNode& requisito) const;

private:
    SkillTreeRules regras_;
    std::vector<SkillTreeDef> arvores_;
};

enum class SkillUpgrade { Ok, Inexistente, Nivel, Requisito, SemPontos, Maximo };

// Regras da árvore para um personagem. Os graus salvos nunca são usados direto: o que não vale mais
// (classe trocada, nó removido, limite menor, pontos demais) é ignorado e os pontos voltam.
class SkillTree {
public:
    static SkillGrades grades(const GameData& data, const Entity& e);
    static int grade(const GameData& data, const Entity& e, const std::string& habilidade);
    static int freePoints(const GameData& data, const Entity& e);
    // Dá para subir um grau agora?
    static SkillUpgrade check(const GameData& data, const Entity& e, const std::string& habilidade);
    // Gasta um ponto. Quem chama refaz a ficha (vida e energia máximas podem mudar).
    static SkillUpgrade upgrade(const GameData& data, Entity& e, const std::string& habilidade);
    // Devolve todos os pontos gastos. false se não havia nenhum.
    static bool reset(const GameData& data, Entity& e);
    // Soma das passivas evoluídas.
    static AbilityMods mods(const GameData& data, const Entity& e);
};

// Efeito da passiva com `grau` graus (o do arquivo é o de um grau).
AbilityEffect effectAtGrade(const AbilityEffect& e, int grau);

} // namespace warlock
