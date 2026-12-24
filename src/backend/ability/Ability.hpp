#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// [habilidades] Habilidades por raça (issue #21) e por classe (issue #148), de assets/data/habilidades.json.
enum class AbilityKind : uint8_t { Passiva, Ativa };

// Efeito de combate.json (sangramento, choque...) que a habilidade deixa nos alvos atingidos.
struct AbilityStatus {
    std::string efeito;
    float potencia = 1.0f;
};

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
    std::vector<AbilityStatus> aplica;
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
    // Só em passivas (#149)
    float vidaMax = 0.0f;
    float energiaMax = 0.0f;
    float critico = 0.0f;         // chance somada nos golpes
    float multHabilidade = 1.0f;  // dano das habilidades
    float multCusto = 1.0f;       // energia gasta pelas habilidades
    float multRecarga = 1.0f;     // recarga das habilidades

    bool temBonus() const {
        return invulneravel || multDano != 1.0f || reducaoDano > 0.0f || multVelocidade != 1.0f || regenVida > 0.0f ||
               regenEnergia > 0.0f;
    }
    bool temAlvo() const {
        return (raio > 0.0f || alcance > 0.0f) && (dano > 0.0f || atordoa > 0.0f || marca > 0.0f || !aplica.empty());
    }
};

struct AbilityDef {
    std::string id;
    std::string raca;    // vazio = qualquer raça da classe
    std::string classe;  // vazio = habilidade da raça
    std::string nome;
    std::string descricao;
    AbilityKind tipo = AbilityKind::Ativa;
    int nivel = 1;
    float custo = 0.0f;
    float recarga = 0.0f;
    std::array<uint8_t, 3> cor{150, 200, 255};
    AbilityEffect efeito;

    bool deItem() const;
    // O personagem desta raça e classe tem a habilidade (sem olhar o nível)?
    bool permite(const std::string& racaId, const std::string& classeId) const;
};

// Soma das passivas liberadas e dos bônus ativos de um personagem.
struct AbilityMods {
    float multDano = 1.0f;
    float reducaoDano = 0.0f;
    float multVelocidade = 1.0f;
    float multXp = 1.0f;
    float regenVida = 0.0f;
    float regenEnergia = 0.0f;
    float vidaMax = 0.0f;
    float energiaMax = 0.0f;
    float critico = 0.0f;
    float multHabilidade = 1.0f;
    float multCusto = 1.0f;
    float multRecarga = 1.0f;
    bool invulneravel = false;
    void add(const AbilityEffect& e);
    void add(const AbilityMods& o);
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
    // Só as da raça, sem as de classe.
    std::vector<const AbilityDef*> forRace(const std::string& raca) const;
    // Só as da classe que esta raça pode usar.
    std::vector<const AbilityDef*> forClass(const std::string& raca, const std::string& classe) const;
    // Ativas da raça e, com `classe`, também as da classe, na ordem do arquivo.
    std::vector<const AbilityDef*> actives(const std::string& raca, const std::string& classe = {}) const;
    // Habilidades da raça e da classe que liberam em (nivelAnterior, nivelNovo].
    std::vector<const AbilityDef*> unlockedBetween(const std::string& raca, int nivelAnterior, int nivelNovo,
                                                   const std::string& classe = {}) const;
    // Teclas de quem ainda não equipou nada. Sem classe escolhida (save antigo), só as da raça, onde
    // sempre estiveram; com classe escolhida, raça e classe em ordem de nível, a da classe primeiro.
    std::vector<const AbilityDef*> defaultLoadout(const std::string& raca, const std::string& classe,
                                                  bool classeEscolhida) const;
    // O que está em cada tecla (sempre regras().teclas posições; nullptr = tecla vazia). `equipadas` é a
    // lista salva: vazia = teclas padrão, "" = tecla que o jogador esvaziou. Id que o personagem não pode
    // usar (raça ou classe trocada, habilidade removida) cede a tecla a uma das padrão.
    std::vector<const AbilityDef*> loadout(const std::string& raca, const std::string& classe, bool classeEscolhida,
                                           const std::vector<std::string>& equipadas) const;
    // Passivas da raça liberadas no nível. As de classe ficam de fora: valem pela árvore (#149).
    AbilityMods passives(const std::string& raca, int nivel) const;

private:
    AbilityRules regras_;
    std::vector<AbilityDef> lista_;
};

} // namespace warlock
