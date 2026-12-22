#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// [habilidades] Habilidades por raça (issue #21), de assets/data/habilidades.json.
enum class AbilityKind : uint8_t { Passiva, Ativa };

struct AbilityEffect {
    // Instantâneo (ativas)
    float dano = 0.0f;
    std::string tipoDano = "arcano";  // fisico | energia | arcano
    float alcance = 0.0f;   // m: cone à frente (com angulo)
    float angulo = 70.0f;   // graus
    float raio = 0.0f;      // m: área em volta do usuário (vence o cone)
    float atordoa = 0.0f;   // s
    float impulso = 0.0f;   // m/s para a frente
    float cura = 0.0f;
    float energia = 0.0f;
    // Bônus no usuário (duracao) ou sempre (passivas)
    float duracao = 0.0f;
    bool invulneravel = false;
    float multDano = 1.0f;
    float reducaoDano = 0.0f;
    float multVelocidade = 1.0f;
    float marca = 0.0f;     // dano extra que os alvos atingidos recebem por `duracao`
    float multXp = 1.0f;
    float regenVida = 0.0f;
    float regenEnergia = 0.0f;

    bool temBonus() const {
        return invulneravel || multDano != 1.0f || reducaoDano > 0.0f || multVelocidade != 1.0f || regenVida > 0.0f ||
               regenEnergia > 0.0f;
    }
    bool temAlvo() const { return (raio > 0.0f || alcance > 0.0f) && (dano > 0.0f || atordoa > 0.0f || marca > 0.0f); }
};

struct AbilityDef {
    std::string id;
    std::string raca;
    std::string nome;
    std::string descricao;
    AbilityKind tipo = AbilityKind::Ativa;
    int nivel = 1;
    float custo = 0.0f;
    float recarga = 0.0f;
    std::array<uint8_t, 3> cor{150, 200, 255};
    AbilityEffect efeito;
};

// Soma das passivas liberadas e dos bônus ativos de um personagem.
struct AbilityMods {
    float multDano = 1.0f;
    float reducaoDano = 0.0f;
    float multVelocidade = 1.0f;
    float multXp = 1.0f;
    float regenVida = 0.0f;
    float regenEnergia = 0.0f;
    bool invulneravel = false;
    void add(const AbilityEffect& e);
};

struct AbilityRules {
    int teclas = 4;
    float escalaPorNivel = 0.05f;
    float marcaPadrao = 6.0f;  // s da marca quando a habilidade não diz a duração
};

class AbilityDatabase {
public:
    // Habilidades com esta "raca" não pertencem a nenhuma raça: são buffs, curas graduais e granadas
    // de consumíveis (itens.json, efeito.habilidade). Não entram nas teclas 1-4 nem nas passivas.
    static constexpr const char* kRacaItem = "item";
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const AbilityRules& regras() const { return regras_; }
    const std::vector<AbilityDef>& all() const { return lista_; }
    const AbilityDef* find(const std::string& id) const;
    std::vector<const AbilityDef*> forRace(const std::string& raca) const;
    std::vector<const AbilityDef*> actives(const std::string& raca) const;  // ordem das teclas 1..4
    // Habilidades da raça que liberam em (nivelAnterior, nivelNovo].
    std::vector<const AbilityDef*> unlockedBetween(const std::string& raca, int nivelAnterior, int nivelNovo) const;
    // Passivas liberadas no nível.
    AbilityMods passives(const std::string& raca, int nivel) const;

private:
    AbilityRules regras_;
    std::vector<AbilityDef> lista_;
};

} // namespace warlock
