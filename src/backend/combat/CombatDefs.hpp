#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// [#94] Efeito de arma (assets/data/combate.json, lista "efeitos"): o que acontece
// com o alvo além do dano do golpe. O que é feito de cada tipo vem dos dados.
enum class EffectKind : uint8_t {
    Dano,          // dano ao longo do tempo (queimadura, sangramento)
    Choque,        // dano extra imediato de energia + atordoamento curto
    Dreno,         // rouba energia do alvo ao longo do tempo
    Impacto,       // empurra o alvo e o atordoa
    QuebraDefesa,  // reduz a defesa do alvo por um tempo
    Area,          // dano em área ao redor do alvo
};
bool effectKindFromId(const std::string& id, EffectKind* out);

struct EffectDef {
    std::string id;
    std::string nome;
    std::string descricao;        // texto do tooltip (dados)
    EffectKind tipoEfeito = EffectKind::Dano;
    std::string tipo = "fisico";  // tipo de dano (casa com a resistência do alvo)
    float duracao = 0.0f;         // s que o efeito dura (0 = instantâneo)
    float tick = 1.0f;            // s entre os passos de dano/dreno
    float dano = 0.0f;            // fração do dano do golpe (por tick no Dano; de uma vez no Choque/Area/Impacto)
    float forca = 0.0f;           // Choque/Impacto: s de atordoamento; Dreno: energia por tick;
                                  // QuebraDefesa: fração da defesa perdida
    float impulso = 0.0f;         // Impacto: m/s de empurrão
    float raio = 0.0f;            // Area: m ao redor do alvo
    std::array<uint8_t, 3> cor{255, 255, 255};  // cor do aviso/partículas
};

// [#94] Efeito que a arma carrega: chance de cada golpe aplicá-lo e potência.
struct WeaponEffect {
    std::string id;
    float chance = 1.0f;  // 0..1 por golpe (golpes fortes somam via multDano)
    float potencia = 1.0f;
};

// [#94] Faixa de uma raridade (tabela "raridades"): referência de equilíbrio das armas.
struct RarityBand {
    std::string id;
    float dpsMin = 0.0f, dpsMax = 999.0f;  // dano por segundo base: (dano da arma + bônus do item) / recarga
    int efeitosMax = 0;
    int valorMin = 0, valorMax = 100000;
    int nivelMax = 99;  // requisito de nível máximo
};

// [#124] Projétil que a arma dispara (bloco "projetil"): o golpe prepara (puxa a corda), solta e o
// dano só chega com o projétil. Sem o bloco, o disparo acerta na hora.
struct ProjectileDef {
    std::string tipo;         // visual: flecha | virote
    float velocidade = 0.0f;  // m/s; 0 = a arma não dispara projétil
    float preparo = 0.0f;     // s do clique até soltar (golpes lentos demoram na mesma proporção da recarga)
    bool ativo() const { return velocidade > 0.0f; }
};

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
    std::vector<WeaponEffect> efeitos;  // [#94] efeitos da arma (dados, não código)
    ProjectileDef projetil;             // [#124] arco e besta
};

// [golpes] Entrada do jogador: clique esquerdo (leve) ou direito (forte).
enum class AttackInput : uint8_t { Leve, Forte };

// [golpes] Como o golpe aparece no corpo (o frontend escolhe o clipe ou a pose).
// [armas] Corte, CortePesado, CorteGiratorio e Estocada usam o clipe de golpe da arma
// empunhada (espada, martelo...); Tiro, o de disparo (pistola, arco).
// [#94] Facada (adagas, golpes curtos e rápidos), Esmagar (pesada, impacto no chão), Rajada (fuzil),
// Feitico (cajado, projétil arcano).
enum class StrikeAnim : uint8_t { Jab, Cross, Chute, ChuteGiratorio, Voadora, Corte, CortePesado, CorteGiratorio, Estocada, Tiro,
                                  Facada, Esmagar, Rajada, Feitico };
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
    std::vector<EffectDef> efeitos;      // [#94]
    std::vector<RarityBand> raridades;   // [#94]

    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // Arma pelo id; se não existir, a primeira da lista (ou uma padrão).
    const WeaponDef& weapon(const std::string& id) const;
    const WeaponDef* find(const std::string& id) const;
    const StrikeDef* findStrike(const std::string& id) const;  // [golpes]
    const StrikeStyle* findStyle(const std::string& id) const; // [armas] nullptr = punhos (padrão)
    const EffectDef* findEffect(const std::string& id) const;  // [#94]
    const RarityBand* findRarity(const std::string& id) const; // [#94]
};

} // namespace warlock
