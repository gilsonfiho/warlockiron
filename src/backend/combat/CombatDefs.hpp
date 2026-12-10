#pragma once

#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// Arma ou golpe corpo a corpo (assets/data/combate.json, lista "armas").
struct WeaponDef {
    std::string id;
    std::string nome;
    std::string tipo = "fisico";  // fisico | energia | arcano (casa com as resistências da raça)
    float dano = 8.0f;
    float alcance = 1.5f;         // m, da borda do corpo do atacante à do alvo
    float angulo = 80.0f;         // graus: abertura do cone à frente do atacante
    float recarga = 0.6f;         // s entre golpes
    float custoEnergia = 4.0f;
    float travaGolpe = 0.3f;      // s com o movimento reduzido durante o golpe
};

// Regras gerais do combate.
struct CombatRules {
    float tempoRenascer = 4.0f;      // s até o jogador renascer no ponto seguro
    float tempoRenascerNpc = 25.0f;  // s até um NPC morto renascer em casa
    float vidaAoRenascer = 1.0f;     // fração da vida máxima ao renascer
    float danoMinimo = 1.0f;
    float bonusForca = 0.04f;        // +4% de dano por ponto de força acima de 5
    float resistenciaMax = 0.75f;    // limites das resistências por raça
    float fraquezaMax = -0.5f;
    float esperaRegen = 6.0f;        // s sem levar dano até a vida voltar a subir
    float regenVida = 2.0f;          // vida por segundo fora de combate
    float movimentoNoGolpe = 0.3f;   // fração da velocidade durante o golpe
    bool atacarNeutros = false;      // o jogador só fere quem é hostil
};

// IA hostil simples: perseguir, atacar e voltar para casa.
struct HostileAiDefs {
    float raioAgressao = 9.0f;   // m: vê o jogador e parte para cima
    float raioDesistir = 20.0f;  // m da casa: além disso, desiste e volta
    float raioPerder = 16.0f;    // m do jogador: perdeu de vista, volta
    bool correr = true;          // persegue correndo
    bool curarAoVoltar = true;   // ao chegar em casa recupera a vida
};

struct CombatDefs {
    CombatRules regras;
    HostileAiDefs ia;
    std::vector<WeaponDef> armas;

    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // Arma pelo id; se não existir, a primeira da lista (ou uma padrão).
    const WeaponDef& weapon(const std::string& id) const;
    const WeaponDef* find(const std::string& id) const;
};

} // namespace warlock
