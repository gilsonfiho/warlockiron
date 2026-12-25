#pragma once

#include <map>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "item/ItemQuantity.hpp"
#include "race/Race.hpp"

namespace warlock {

// [classes] Classe de personagem (#143), de assets/data/classes.json. Soma-se à raça: todos os
// campos são ajustes sobre a ficha dela, e uma classe sem ajuste nenhum não muda nada.
struct ClassDef {
    std::string id;
    std::string nome;
    std::string descricao;
    std::vector<std::string> racas;            // raças que podem escolhê-la
    Attributes atributos{0, 0, 0, 0, 0, 0};    // somados aos da raça (podem ser negativos)
    float vida = 0.0f;                         // somada à vida máxima
    float energia = 0.0f;                      // somada à energia máxima
    float velocidade = 1.0f;                   // multiplica a velocidade
    float dano = 1.0f;                         // multiplica o dano dos golpes, como o da raça
    std::map<std::string, float> resistencias; // tipo de dano -> fração somada à da raça
    std::vector<std::string> crescimento;      // ciclo de atributos ganhos com o nível

    std::map<std::string, std::vector<ItemQuantity>> kit; // "padrao" e um por raça (#147)

    // Kit inicial da classe: "padrao" + o da raça. Vazio = vale o kit por raça de itens.json.
    std::vector<ItemQuantity> kitInicial(const std::string& racaId) const;
    bool permiteRaca(const std::string& racaId) const;
    float resistencia(const std::string& tipo) const;
};

class ClassRegistry {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    // Confere contra as raças: ids existentes, toda raça com classe e com padrão válido.
    bool validate(const RaceRegistry& racas, std::vector<std::string>* errors = nullptr) const;

    const std::vector<ClassDef>& all() const { return classes_; }
    const ClassDef* find(const std::string& id) const;
    // Classes que a raça pode escolher, na ordem do arquivo.
    std::vector<const ClassDef*> forRace(const std::string& racaId) const;
    // A classe pedida, só se existir e a raça puder usá-la (senão nullptr).
    const ClassDef* findFor(const std::string& racaId, const std::string& classeId) const;
    // Classe de quem ainda não escolheu (saves antigos e jogo sem tela de escolha). nullptr = raça sem classes.
    const ClassDef* defaultFor(const std::string& racaId) const;

    // Atributos da classe no nível: ajuste fixo + crescimento. Calculado do nível, nunca vai no save:
    // trocar a classe ou os números dela refaz a ficha inteira.
    Attributes attributesAt(const ClassDef* classe, int nivel) const;

private:
    int crescimentoACada_ = 0;
    std::vector<ClassDef> classes_;
    std::map<std::string, std::string> padrao_;
};

} // namespace warlock
