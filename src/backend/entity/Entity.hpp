#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "progression/Progression.hpp"

namespace warlock {

using EntityId = uint32_t;
constexpr EntityId kInvalidEntity = 0;

enum class EntityKind { Player, Npc };

// Intenção de movimento de um frame. O jogador gera isso a partir do teclado
// (no futuro, chega pela rede); a IA dos NPCs gera o mesmo comando.
struct MoveInput {
    Vec3 direcao;        // direção no plano XZ, módulo 0..1
    bool correr = false;
    bool pular = false;  // consumido no próximo passo de simulação
    bool subir = false;  // [montarias] Espaço segurado: voadora sobe
    bool descer = false; // Ctrl segurado: a pé agacha; [montarias] voadora desce
};

// [sopro] Sopro de fogo em andamento (issue #178; regras em mount/MountBreath).
enum class BreathPhase : uint8_t { Nenhuma, Preparo, Jato };
struct BreathState {
    BreathPhase fase = BreathPhase::Nenhuma;
    float tempo = 0.0f;      // s na fase
    float proximo = 0.0f;    // s até o próximo acerto
    float recarga = 0.0f;    // s até poder cuspir de novo
    Vec3 dir{0.0f, 0.0f, 1.0f};  // para onde o jato vai
    float alcance = 0.0f;    // m que a chama ocupa agora
    bool espalha = false;    // bateu no chão ou numa parede
    uint32_t usos = 0;       // sobe a cada sopro
};

// [montarias] Montaria em uso (id em montarias.json; vazio = a pé).
struct MountState {
    std::string id;
    bool voando = false;    // fora do chão numa montaria voadora
    float raioAPe = 0.35f;  // raio de colisão para restaurar ao desmontar
    BreathState sopro;      // [sopro]
    bool ativa() const { return !id.empty(); }
};

struct Stats {
    float vida = 100.0f;
    float vidaMax = 100.0f;
    float energia = 100.0f;
    float energiaMax = 100.0f;
};

// [#124] Medidas do arco no modelo (m, eixo Z): onde a mão pega e as pontas da corda, que o
// frontend desenha à parte para poder puxar.
struct BowShape {
    float pega = 0.0f;
    float pontaY = 0.0f;  // 0 = não é arco de corda (besta, pistola...)
    float pontaZ = 0.0f;
    bool empty() const { return pontaY <= 0.0f; }
};

// [armas] Arma na mão, para o frontend desenhar (itens.json, bloco "visual").
// modelo: .glb relativo a assets/; mao: "direita" ou "esquerda"; postura e
// golpe: clipes do .glb do personagem (braço segurando e golpe com a arma).
struct WeaponVisual {
    std::string item;     // id do item equipado
    std::string modelo;
    std::string mao = "direita";
    std::string postura;  // ex.: Sword_Idle (só o braço da arma)
    std::string golpe;    // ex.: Sword_Attack
    std::array<uint8_t, 3> cor{255, 255, 255};  // brilho do rastro e do disparo
    uint8_t raridade = 0;  // [#94] Rarity do item (0 comum .. 4 lendário): brilho da arma na mão
    BowShape arco;         // [#124]
    bool empty() const { return modelo.empty(); }
};

// [roupas] Peça vestida (cabeça, torso ou pernas): o frontend desenha uma
// camada sobre o corpo, na região dos ossos do slot, com a cor do item.
struct WornPiece {
    std::string item;    // id do item equipado (vazio = nada vestido)
    std::string modelo;  // pasta em models/outfits (vazio = o id do item)
    std::array<uint8_t, 3> cor{255, 255, 255};
    bool tingida = false;                   // tintura aplicada: `tinta` pinta o modelo e a casca
    std::array<uint8_t, 3> tinta{255, 255, 255};
    float brilho = 0.0f;                    // 0 comum; épico ~0.3; lendário pulsa (raridade)
    bool pulsa = false;
    bool empty() const { return item.empty(); }
    const std::string& pasta() const { return modelo.empty() ? item : modelo; }
    bool operator==(const WornPiece& o) const {
        return item == o.item && modelo == o.modelo && cor == o.cor && tingida == o.tingida && tinta == o.tinta &&
               brilho == o.brilho && pulsa == o.pulsa;
    }
};

struct Outfit {
    WornPiece cabeca;
    WornPiece torso;
    WornPiece pernas;
    WornPiece maos;
    WornPiece pes;
    WornPiece costas;
    bool empty() const {
        return cabeca.empty() && torso.empty() && pernas.empty() && maos.empty() && pes.empty() && costas.empty();
    }
};

// Estado de combate (vida e energia ficam em Stats). Os contadores só sobem:
// o frontend compara com o último valor visto para tocar golpe e reação.
// [#94] Efeito de arma em andamento no alvo (queimadura, sangramento, dreno, quebra de defesa).
struct StatusEffect {
    std::string id;         // id em combate.json, "efeitos"
    float tempo = 0.0f;     // s restantes
    float proximo = 0.0f;   // s até o próximo passo (dano ou dreno)
    float dano = 0.0f;      // dano por passo (já com a potência da arma)
    float forca = 0.0f;     // dreno por passo ou fração de defesa perdida
    uint32_t fonte = 0;     // EntityId de quem aplicou (recebe o dreno e o crédito da morte)
};

struct CombatState {
    bool vivo = true;
    std::string arma;            // id em combate.json; vazio = arma padrão da raça
    float recarga = 0.0f;        // s até poder golpear de novo
    float travaGolpe = 0.0f;     // s em que o golpe segura o movimento
    float tempoMorto = 0.0f;     // s desde a morte
    float desdeDano = 1e9f;      // s desde o último dano recebido
    float ultimoDano = 0.0f;     // valor do último dano recebido
    EntityId ultimoAgressor = kInvalidEntity;
    uint32_t golpes = 0;         // golpes desferidos
    uint32_t danos = 0;          // golpes recebidos
    uint32_t renascimentos = 0;
    bool temCasa = false;        // NPC: renasce em `casa`
    Vec3 casa;
    bool renasce = true;         // [mobs] false: fica caído até o spawner removê-lo
    float multDano = 1.0f;       // [mobs] multiplicador extra do dano causado (nível do mob)
    float bonusDano = 0.0f;      // [armas] somado ao dano da arma (equipamento)
    float defesa = 0.0f;         // [armas] reduz o dano recebido (equipamento)
    // [inventario] bônus do equipamento: chance de crítico, vida/s e resistência extra por tipo de dano
    float critico = 0.0f;
    float regenEquip = 0.0f;
    float resFisico = 0.0f;
    float resEnergia = 0.0f;
    float resArcano = 0.0f;
    float resistenciaExtra(const std::string& tipo) const {
        return tipo == "fisico" ? resFisico : tipo == "energia" ? resEnergia : tipo == "arcano" ? resArcano : 0.0f;
    }
    // [golpes] último golpe e combo em andamento
    std::string golpe;                // id do último golpe (combate.json, "golpes")
    uint8_t golpeAnim = 0;            // StrikeAnim do último golpe (o frontend escolhe a pose)
    bool golpeNoAr = false;           // o último golpe saiu no ar
    std::vector<uint8_t> comboSeq;    // entradas emendadas (AttackInput) dentro da janela
    float comboTempo = 0.0f;          // s que ainda dá para emendar o próximo golpe
    // [#124] tiro com projétil: tempo total de preparo, quanto falta para soltar e disparos feitos
    float preparoTiro = 0.0f;
    float faltaSoltar = 0.0f;
    uint32_t disparos = 0;
    float atordoado = 0.0f;           // s sem poder golpear (levou golpe que atordoa)
    uint32_t combos = 0;              // combos completados
    // [habilidades] bônus em vigor (passivas + ativas), recalculados pelo AbilitySystem
    float multDanoHabil = 1.0f;       // multiplica o dano causado
    float reducaoDano = 0.0f;         // fração do dano recebido que some
    float multVelocidade = 1.0f;      // multiplica a velocidade de movimento
    bool invulneravel = false;        // não recebe dano
    float criticoHabil = 0.0f;        // chance de crítico somada à do equipamento (#149)
    float marca = 0.0f;               // fração de dano extra recebido (Análise de Alvo)
    float marcaTempo = 0.0f;          // s até a marca sumir
    // [#94] efeitos de arma em andamento e a fração da defesa perdida por eles
    std::vector<StatusEffect> status;
    float defesaQuebrada = 0.0f;
};

// [habilidades] Habilidades de raça do personagem (issue #21).
struct AbilityBuff {
    std::string id;
    float tempo = 0.0f;  // s restantes
};
struct AbilityState {
    std::map<std::string, float> recargas;  // s até poder usar de novo
    std::vector<AbilityBuff> buffs;         // bônus ativos
    uint32_t usos = 0;                      // sobe a cada uso (o frontend toca o efeito)
    std::string ultima;                     // id da última usada
};

struct Entity {
    EntityId id = kInvalidEntity;
    EntityKind kind = EntityKind::Npc;
    std::string nome;
    std::string racaId;
    std::string classeId;          // [classes] id em classes.json (só o jogador; vazio = sem classe)
    bool classeEscolhida = false;  // false = classe padrão da raça, o jogador ainda não escolheu
    std::string faccaoId;
    std::string modelo;      // opcional: .glb (relativo a assets/) que substitui o modelo da raça

    // Física (pos = ponto no chão, entre os pés)
    Vec3 pos;
    Vec3 vel;
    float yaw = 0.0f;
    bool noChao = true;
    float raio = 0.35f;
    float altura = 1.8f;
    float escala = 1.0f;     // multiplicador visual (proporção da raça)
    float elevacao = 0.0f;   // [#82] m acima do chão só no desenho (mob que paira); não muda a física
    bool pilotando = false;  // [pilotar] dentro de um veículo/montaria: sem física nem desenho próprios

    // Movimento
    float velocidade = 4.0f;  // caminhada, m/s
    float multCorrida = 1.8f;
    float forcaPulo = 6.0f;
    MoveInput input;

    // Estado para o frontend animar
    bool correndo = false;
    bool agachado = false;  // [#168] agachado a pé (Ctrl no chão)
    float velocidadeAtual = 0.0f;  // m/s no plano XZ
    float tempoNoAr = 0.0f;

    Stats stats;
    Progress progresso;  // nível e XP (jogador; mobs usam só o nível)
    CombatState combate;
    WeaponVisual empunhada;
    Outfit vestes;  // [roupas] roupas e armaduras desenhadas no corpo
    AbilityState habilidades;  // [habilidades]  // [armas] arma desenhada na mão (vazio = mãos livres)

    MountState montaria;  // [montarias]

    // [mobs] mob do mundo aberto (id em mobs.json); o nível dele fica em progresso.nivel.
    std::string mobId;

    // [fauna] Só visual: altura do voo acima do chão (m) e pose de pastar (animação "pastar").
    float alturaVoo = 0.0f;
    bool pastando = false;
};

} // namespace warlock
