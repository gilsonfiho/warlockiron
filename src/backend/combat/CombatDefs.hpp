#pragma once

#include <cstdint>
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
    float impulso = 0.0f;         // [#82] m/s de avanço ao golpear sem golpe especial (investida de mob)
    std::string estilo;           // [armas] id em "estilos" (golpes da arma); vazio = punhos
};

// [golpes] Entrada do jogador: clique esquerdo (leve) ou direito (forte).
enum class AttackInput : uint8_t { Leve, Forte };

// [golpes] Como o golpe aparece no corpo (o frontend escolhe o clipe ou a pose).
// [armas] Corte, CortePesado, CorteGiratorio e Estocada usam o clipe de golpe da arma
// empunhada (espada, martelo...); Tiro, o de disparo (pistola, arco).
enum class StrikeAnim : uint8_t { Jab, Cross, Chute, ChuteGiratorio, Voadora, Corte, CortePesado, CorteGiratorio, Estocada, Tiro };
bool strikeAnimFromId(const std::string& id, StrikeAnim* out);
bool isWeaponStrike(StrikeAnim a);  // [armas] golpe que usa o clipe da arma

// [golpes] Golpe (lista "golpes" em combate.json): modifica a arma equipada.
// Dano, recarga, custo e trava são multiplicadores sobre a arma; alcance soma.
struct StrikeDef {
    std::string id;
    std::string nome;
    StrikeAnim anim = StrikeAnim::Jab;
    float multDano = 1.0f;
    float multRecarga = 1.0f;
    float multCusto = 1.0f;
    float multTrava = 1.0f;
    float alcanceExtra = 0.0f;  // m somados ao alcance da arma
    float angulo = 0.0f;        // graus; 0 = o da arma
    float atordoa = 0.0f;       // s em que o alvo fica sem golpear e quase parado
    float impulso = 0.0f;       // m/s para a frente no início do golpe (avanço, voadora)
};

// [golpes] Combo: sequência de entradas dentro da janela vira um golpe especial.
struct ComboDef {
    std::string id;
    std::string nome;
    std::vector<AttackInput> sequencia;
    std::string golpe;  // id em "golpes"
};

// [golpes] Quais golpes saem de cada botão e quanto tempo o combo espera.
struct StrikeRules {
    std::string leve = "soco";       // clique esquerdo
    std::string forte = "chute";     // clique direito
    std::string aereo = "voadora";   // clique direito no ar
    float janelaCombo = 0.6f;        // s depois da recarga para emendar o próximo golpe
    float bufferEntrada = 0.3f;      // s que um clique antecipado fica guardado
};

// [armas] Estilo de luta de um tipo de arma (lista "estilos"): os golpes de cada
// botão e os combos próprios. Janela e buffer vêm de golpes_regras.
struct StrikeStyle {
    std::string id;
    StrikeRules regras;
    std::vector<ComboDef> combos;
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
    float defesaPorPonto = 0.015f;   // [armas] fração do dano que cada ponto de defesa segura
    float defesaMax = 0.6f;          // [armas] teto da redução por defesa
    float criticoMult = 1.5f;        // [inventario] dano do golpe crítico (chance vem do equipamento)
    float ritmoAcoes = 1.0f;         // [#60] divide recarga e trava dos golpes do jogador (>1 = mais rápido)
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
    StrikeRules golpesRegras;            // [golpes]
    std::vector<StrikeDef> golpes;       // [golpes]
    std::vector<ComboDef> combos;        // [golpes]
    std::vector<StrikeStyle> estilos;    // [armas]

    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // Arma pelo id; se não existir, a primeira da lista (ou uma padrão).
    const WeaponDef& weapon(const std::string& id) const;
    const WeaponDef* find(const std::string& id) const;
    const StrikeDef* findStrike(const std::string& id) const;  // [golpes]
    const StrikeStyle* findStyle(const std::string& id) const; // [armas] nullptr = punhos (padrão)
};

} // namespace warlock
