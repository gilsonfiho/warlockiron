#pragma once

#include <functional>
#include <string>
#include <vector>

#include "combat/CombatDefs.hpp"
#include "world/World.hpp"

namespace warlock {

enum class CombatEventType { Acerto, Morte, Renascer, Combo, Disparo };  // [golpes] Combo: combo completado; [#124] Disparo: soltou a flecha

// O que aconteceu num passo: o frontend usa para números de dano, barras e
// sons; o gancho onKill usa as mortes (XP e saque, issue #18).
struct CombatEvent {
    CombatEventType tipo = CombatEventType::Acerto;
    EntityId atacante = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    float dano = 0.0f;
    Vec3 pos;  // onde o alvo estava
    std::string golpe;  // [golpes] nome do golpe (Acerto) ou do combo (Combo)
};

// [golpes] Golpe escolhido para uma entrada: o golpe, o combo que ele fecha (se
// fechar) e como fica a sequência emendada depois dele.
struct StrikeChoice {
    const StrikeDef* golpe = nullptr;  // nullptr = sem golpes em combate.json (só a arma)
    const ComboDef* combo = nullptr;
    std::vector<uint8_t> sequencia;
};

// [#124] Projétil em voo (ou cravado, por um instante, no que parou a flecha).
struct Projectile {
    uint32_t id = 0;
    EntityId atirador = kInvalidEntity;
    EntityId alvo = kInvalidEntity;  // a flecha corrige o rumo até ele; kInvalidEntity = voa reto
    std::string tipo;                // visual (combate.json, "projetil")
    std::string arma;                // arma que disparou: trocar de arma no meio do voo não muda o tiro
    std::string golpe;               // id do golpe
    float dano = 0.0f;               // dano antes das defesas do alvo
    Vec3 origem;
    Vec3 pos;
    Vec3 vel;
    float alcance = 0.0f;            // m até perder força e cair
    float percorrido = 0.0f;
    bool cravado = false;
    float tempo = 0.0f;              // s desde o disparo ou, cravado, desde o impacto
};

// Lógica de combate corpo a corpo. Não conhece raylib: recebe pedidos de
// golpe (do jogador ou da IA) e altera vida, energia e estado das entidades
// do World. Números vêm de combate.json e do bloco "combate" de racas.json.
class CombatSystem {
public:
    // Ponto seguro onde o jogador renasce.
    void setRespawnPoint(const Vec3& pos, float yaw = 0.0f) {
        respawn_ = pos;
        respawnYaw_ = yaw;
    }
    const Vec3& respawnPoint() const { return respawn_; }

    // Regras: as de world.data()->combate, ou as padrão sem dados.
    const CombatDefs& defs(const World& world) const;
    const WeaponDef& weaponFor(const World& world, const Entity& e) const;

    // Dano final de `atacante` em `alvo` com a arma dele (força, multiplicador
    // da raça e resistência do alvo ao tipo de dano).
    // [golpes] `golpe` multiplica o dano (murro, chute, combo...).
    float computeDamage(const World& world, const Entity& atacante, const Entity& alvo,
                        const StrikeDef* golpe = nullptr) const;

    // [habilidades] Parte final do dano, comum a golpes e habilidades: bônus de
    // habilidade do atacante, marca e redução do alvo, resistência racial e defesa.
    float finishDamage(const World& world, const Entity& atacante, const Entity& alvo, float dano,
                       const std::string& tipo) const;
    // [habilidades] Dano de habilidade (`nome` vai no evento de acerto).
    void applyAbilityDamage(World& world, Entity& atacante, Entity& alvo, float base, const std::string& tipo,
                            const std::string& nome);

    // [golpes] Qual golpe sai desta entrada: no ar o forte vira voadora; dentro
    // da janela, a sequência emendada que bate com um combo vira o golpe dele.
    StrikeChoice chooseStrike(const World& world, const Entity& atacante, AttackInput entrada) const;

    // `atacante` pode ferir `alvo`? (vivo, não é ele mesmo, facção hostil).
    bool canHarm(const World& world, const Entity& atacante, const Entity& alvo) const;
    bool canAttack(const World& world, const Entity& e) const;  // vivo, sem recarga, com energia

    // Desfere um golpe. `mira` (yaw) vira o atacante antes de procurar o alvo
    // (o jogador mira com a câmera). Acerta o alvo válido mais próximo dentro do
    // alcance e do cone, com linha de visão. Retorna o atingido, kInvalidEntity
    // se errou, ou false em `golpeou` se nem chegou a golpear.
    // [#124] Arma com projétil: só começa o tiro (retorna kInvalidEntity); o dano vem no update().
    // [golpes] `entrada`: leve (clique esquerdo, a IA usa este) ou forte (direito).
    EntityId attack(World& world, EntityId atacante, const float* mira = nullptr, bool* golpeou = nullptr,
                    AttackInput entrada = AttackInput::Leve);

    // [#94] Aplica a `alvo` os efeitos da arma de `atacante` depois de um golpe que causou `danoGolpe`.
    // `forca` multiplica as chances (golpes fortes). Retorna quantos efeitos entraram.
    int applyWeaponEffects(World& world, Entity& atacante, Entity& alvo, const WeaponDef& arma, float danoGolpe,
                           float forca = 1.0f);
    // [#94] Aplica um efeito (por id) direto, sem rolar chance: usado pelos testes e por habilidades.
    bool applyEffect(World& world, Entity& atacante, Entity& alvo, const std::string& id, float danoBase,
                     float potencia = 1.0f);
    // [#94] Tem o efeito `id` em andamento?
    static bool hasStatus(const Entity& e, const std::string& id);

    // Aplica dano direto (golpe, armadilha, queda...). Mata se zerar a vida.
    void applyDamage(World& world, Entity& alvo, float dano, EntityId atacante);

    // Recargas, regeneração e renascimento. Chamar no passo fixo, antes de World::update.
    void update(World& world, float dt);

    // [#124] Flechas e virotes em voo, para o frontend desenhar.
    const std::vector<Projectile>& projectiles() const { return projeteis_; }
    void clearProjectiles();  // troca de mundo: esquece tiros em preparo e em voo

    // Eventos acumulados desde a última chamada (o Game drena a cada passo).
    std::vector<CombatEvent> takeEvents();
    const std::vector<CombatEvent>& events() const { return eventos_; }

    // Gancho para XP/saque (issue #18): chamado a cada morte.
    std::function<void(const CombatEvent&)> onKill;

private:
    // [#124] Tiro em preparo (corda sendo puxada).
    struct PendingShot {
        EntityId atirador = kInvalidEntity;
        EntityId alvo = kInvalidEntity;
        std::string arma;
        std::string golpe;
        float yaw = 0.0f;  // mira de quando o tiro começou
        float alcance = 0.0f;
        float angulo = 0.0f;
    };
    // Alvo válido mais próximo no alcance e no cone à frente, com linha de visão.
    Entity* findTarget(World& world, const Entity& a, float alcance, float angulo) const;
    // Dano do golpe antes das defesas do alvo (força, raça, crítico).
    float rawDamage(const World& world, const Entity& atacante, const WeaponDef& w, const StrikeDef* golpe) const;
    // Dano, efeitos da arma e atordoamento do golpe no alvo.
    void landStrike(World& world, Entity& a, Entity& alvo, const WeaponDef& w, const StrikeDef* s, float dano);
    void updateShots(World& world, float dt);        // [#124] preparo -> disparo
    void updateProjectiles(World& world, float dt);  // [#124] voo e impacto
    void release(World& world, Entity& a, const PendingShot& t);

    float resistFactor(const World& world, const Entity& alvo, const std::string& tipo) const;  // [#94]
    void tickStatus(World& world, Entity& e, float dt);                                          // [#94]
    void kill(World& world, Entity& alvo, EntityId atacante);
    void respawn(World& world, Entity& e);

    Vec3 respawn_;
    float respawnYaw_ = 0.0f;
    std::vector<CombatEvent> eventos_;
    std::vector<PendingShot> tiros_;       // [#124]
    std::vector<Projectile> projeteis_;    // [#124]
    uint32_t proximoProjetil_ = 1;
    mutable uint32_t sorteio_ = 2463534242u;  // [inventario] sorteio do golpe crítico (xorshift)
    std::string golpeNome_;  // [golpes] nome do golpe em curso (vai no evento de acerto)
};

} // namespace warlock
