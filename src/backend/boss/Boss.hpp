#pragma once

#include <set>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"
#include "mob/Mob.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// [chefe] Chefe em fases (issue #88). Lógica pura, sem raylib: quem aplica dano,
// cria reforços e desenha é o jogo. Tudo vem de assets/data/chefes.json.
// ---------------------------------------------------------------------------

enum class BossAttackType {
    Pulso,  // círculo em volta do chefe
    Marca,  // círculo onde o jogador estava
    Anel,   // coroa em volta do chefe: perto e longe são seguros
};

struct BossAttack {
    BossAttackType tipo = BossAttackType::Pulso;
    std::string nome;
    float raio = 4.0f;
    float raioInterno = 0.0f;  // só no anel
    float preparo = 1.2f;      // s de aviso no chão antes de acertar
    float dano = 15.0f;
};

struct BossReinforcement {
    std::string mob;  // "" = o da variante (ou nenhum)
    int quantidade = 0;
};

struct BossPhase {
    float vidaAte = 1.0f;  // começa quando a vida cai até esta fração
    std::string nome;
    std::string aviso;
    float intervalo = 4.0f;  // s entre ataques
    float dano = 1.0f;       // multiplicador do dano do golpe do mob
    float velocidade = 0.0f; // m/s; 0 = a do mob
    std::vector<BossAttack> ataques;  // em ciclo, na ordem
    BossReinforcement reforco;        // chega uma vez, ao entrar na fase
};

enum class BossAidType {
    Silencio,  // o chefe fica atordoado
    Cura,      // o jogador recupera vida
};

// Como o confronto muda conforme a escolha do Ato II.
struct BossVariant {
    std::string flag;
    std::string reforco;  // mob das fases que pedem reforço sem dizer qual
    float reforcoDano = 1.0f;  // multiplicador do dano do reforço: cada lado chama um mob de nível diferente
    std::string entrada;  // texto ao começar a luta
    BossAidType ajuda = BossAidType::Silencio;
    float intervalo = 20.0f;
    float valor = 2.0f;  // s de silêncio ou pontos de vida
    std::string aviso;
};

struct BossDef {
    std::string id;
    std::string mob;
    std::string nome;
    Vec3 centro;  // arena fechada, fora do mapa da cidade
    float raio = 18.0f;
    Vec3 entrada;  // onde o jogador surge
    Vec3 nascimento;  // onde o chefe surge
    std::string npc;      // quem conta a revelação dentro da arena (npcs.json)
    std::string descer;   // flag do diálogo que leva à arena (consumida)
    std::string despertar;  // flag do diálogo que acorda o chefe (consumida)
    std::string vitoria;    // flag definida quando ele cai
    std::string tituloVitoria, textoVitoria;
    std::string rotulo, titulo, texto;  // faixa ao chegar na arena
    std::vector<BossPhase> fases;
    std::vector<BossVariant> variantes;

    const BossVariant* variant(const std::set<std::string>& flags) const;
};

class BossDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    const BossDef* find(const std::string& id) const;
    const std::vector<BossDef>& all() const { return chefes_; }

private:
    std::vector<BossDef> chefes_;
};

struct BossStrike {
    BossAttack ataque;
    Vec3 centro;
    float restante = 0.0f;  // s até acertar

    bool hits(const Vec3& p, float raioCorpo = 0.0f) const;
};

struct BossEvent {
    enum class Tipo { Fase, Preparo, Golpe, Ajuda };
    Tipo tipo = Tipo::Fase;
    int fase = 0;
    BossStrike golpe;  // Preparo e Golpe
};

class BossFight {
public:
    // `def` precisa viver tanto quanto a luta.
    void start(const BossDef& def, const std::set<std::string>& flags);
    void stop();
    bool active() const { return def_ != nullptr; }
    const BossDef* def() const { return def_; }
    const BossVariant* variant() const { return variante_; }
    int phaseIndex() const { return fase_; }
    const BossPhase* phase() const;
    const BossStrike* pending() const { return temGolpe_ ? &golpe_ : nullptr; }
    // Mob do reforço da fase atual ("" = nenhum).
    std::string reinforcementMob() const;
    // O mob do reforço como ele luta na câmara: não passeia, não desiste e com o dano da variante.
    MobDef reinforcement(const MobDef& mob) const;

    // `vida` é a fração de vida do chefe. As fases só avançam.
    std::vector<BossEvent> update(float dt, float vida, const Vec3& chefe, const Vec3& jogador);

private:
    const BossDef* def_ = nullptr;
    const BossVariant* variante_ = nullptr;
    int fase_ = -1;
    size_t ataque_ = 0;
    float espera_ = 0.0f;
    float ajuda_ = 0.0f;
    bool temGolpe_ = false;
    BossStrike golpe_;
};

} // namespace warlock
