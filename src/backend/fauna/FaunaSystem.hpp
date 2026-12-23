#pragma once

#include <functional>
#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "core/Random.hpp"
#include "fauna/Fauna.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "world/World.hpp"

namespace warlock {

enum class FaunaState {
    Pastando,    // parado, cabeça baixa
    Vagando,     // andando a um ponto perto da origem
    Alerta,      // viu o jogador: para, encara e vigia
    Fugindo,     // corre (ou voa) para longe do jogador
    Aviso,       // territorial: rosna antes de atacar
    Atacando,    // persegue e golpeia o jogador
    Voltando,    // desistiu da briga: volta para a origem
    Domando,     // confia no jogador durante a doma
};

const char* faunaStateName(FaunaState s);

// Um bicho vivo (ou caído) no mundo. A entidade é um mob comum (MobSystem): vida,
// golpes, XP e saque seguem o caminho dos mobs; só o corpo é conduzido aqui.
struct FaunaInstance {
    EntityId entity = kInvalidEntity;
    std::string especie;
    const FaunaSpec* spec = nullptr;
    int habitat = 0;                 // índice em FaunaSpec::habitats
    int bando = 0;                   // mesmo número = mesma manada (foge junto)
    Vec3 origem;                     // centro do vagar e do território
    FaunaState estado = FaunaState::Vagando;
    float tempo = 0.0f;              // s no estado atual
    float espera = 0.0f;
    Vec3 alvo;
    bool temAlvo = false;
    float preso = 0.0f;
    int travadas = 0;                // vezes seguidas em que a fuga bateu numa parede
    float fugaAte = 0.0f;            // s restantes de pânico (ferido ou assustado)
    bool dormindo = false;           // a lua dele passou: some quando o jogador não vê (ou após a graça)
    float graca = 0.0f;              // s até sumir à força (dormindo)
    float recargaDoma = 0.0f;        // s sem aceitar doma
    bool sumirAoFim = false;         // domado: some quando o tempo do estado acabar
};

// Eventos para o frontend e o Game.
struct FaunaLunarEvent {
    int lua = 0;                         // índice em LunarCycle::luas
    std::vector<std::string> acordam;    // espécies que passam a aparecer
    std::vector<std::string> dormem;     // espécies que somem
};

enum class TameEventType { Iniciou, Sucesso, Falhou };
enum class TameFail { Longe, Assustou, Atacou, Perdeu };

struct TameEvent {
    TameEventType tipo = TameEventType::Iniciou;
    EntityId alvo = kInvalidEntity;
    std::string especie;
    std::string montaria;
    std::string isca;
    int iscaQtd = 0;
    TameFail motivo = TameFail::Perdeu;
    Vec3 pos;
};

enum class TameReason { Ok, NaoDomavel, NivelBaixo, SemIsca, Longe, Esperando, Morto };

struct TameState {
    bool ativa = false;
    EntityId alvo = kInvalidEntity;
    float progresso = 0.0f;   // 0..1
    float fora = 0.0f;        // s seguidos fora das condições
    bool calmo = true;        // as condições valem agora (para o frontend)
    uint32_t golpesNoInicio = 0;
};

// Fauna ambiente: spawn por habitat com limites, comportamento (pacífico foge,
// neutro revida, territorial avisa e ataca, hostil ataca), ciclo lunar e doma.
// Sem raylib nem cidade: pontos vêm de `escolherPonto`.
class FaunaSystem {
public:
    explicit FaunaSystem(uint64_t seed = 0xFA07A5u) : rng_(seed) {}

    void setData(const FaunaDatabase* fauna, const MobDatabase* mobs) {
        fauna_ = fauna;
        mobs_ = mobs;
    }
    void setPointFn(DistrictPointFn fn) { escolherPonto_ = std::move(fn); }
    void setCombat(CombatSystem* combat) { combat_ = combat; }
    void setRealm(const std::string& mundo) { mundo_ = mundo; }
    const std::string& realm() const { return mundo_; }
    void reseed(uint64_t seed) { rng_.reseed(seed); }
    void setSafePoint(const Vec3& p) {
        seguro_ = p;
        temSeguro_ = true;
    }
    // Opcional: diz se um ponto está dentro do mapa jogável (a fuga não sai dele).
    void setInsideFn(std::function<bool(const Vec3&)> fn) { dentro_ = std::move(fn); }
    // Quantos do item o jogador tem na mochila (para a isca da doma).
    void setItemCountFn(std::function<int(const std::string&)> fn) { itens_ = std::move(fn); }

    // Esquece tudo (as entidades somem com o World::reset). Mantém o relógio lunar.
    void clear();

    // Ciclo lunar (s desde o começo da sessão; avança em update).
    float tempo() const { return tempo_; }
    void setTime(float t);                   // testes e depuração: pula para o instante t
    int luaAtual() const;                    // índice em ciclo().luas
    const LunarMoon* lua() const;
    float restanteLua() const;
    const LunarCycle& ciclo() const { return fauna_->ciclo(); }
    std::vector<FaunaLunarEvent> takeLunarEvents();

    // Enche os habitats do mundo atual (respeita a lua).
    void populate(World& world, NpcSystem& npcs, MobSystem& mobs);

    // No passo fixo, depois do CombatSystem::update e do MobSystem::update.
    void update(World& world, NpcSystem& npcs, MobSystem& mobs, float dt);

    // Cria um bicho em `pos` fora dos habitats (testes e eventos).
    EntityId spawn(World& world, NpcSystem& npcs, MobSystem& mobs, const FaunaSpec& spec, const Vec3& pos,
                   int habitat = 0, int bando = 0);

    const std::vector<FaunaInstance>& instances() const { return bichos_; }
    const FaunaInstance* find(EntityId id) const;
    FaunaInstance* find(EntityId id);
    int countInHabitat(const std::string& especie, int habitat) const;  // vivos + caídos
    int pendingInHabitat(const std::string& especie, int habitat) const;
    // Quantos de cada espécie existem agora.
    int count(const std::string& especie) const;

    // ---- Doma ----
    // Domável mais perto do jogador dentro do alcance de oferta (para o prompt), ou kInvalidEntity.
    EntityId tameTarget(const World& world) const;
    TameReason canTame(const World& world, EntityId alvo, int nivelJogador) const;
    bool startTame(World& world, EntityId alvo, int nivelJogador);  // gasta nada: a isca só sai no sucesso
    void cancelTame();
    const TameState& tame() const { return doma_; }
    std::vector<TameEvent> takeTameEvents();
    // Raio de fuga atual (já com o efeito da isca e da corrida); para depuração e HUD.
    float fugaEfetiva(const World& world, const FaunaInstance& f) const;

private:
    struct Pendente {
        std::string especie;
        int habitat = 0;
        float tempo = 0.0f;
    };

    bool habitatAtivo(const FaunaSpec& s, const FaunaHabitat& h) const;
    int trySpawnHabitat(World& world, NpcSystem& npcs, MobSystem& mobs, const FaunaSpec& s, int habitat, int quantidade);
    void fillHabitats(World& world, NpcSystem& npcs, MobSystem& mobs);
    void think(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dt);
    void thinkCalm(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt);
    void thinkFlee(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt);
    void thinkFight(World& world, FaunaInstance& f, Entity& e, const Entity* p, float dist, float dt);
    void updateTame(World& world, float dt);
    void enter(FaunaInstance& f, FaunaState s);
    bool moveTo(World& world, FaunaInstance& f, Entity& e, const Vec3& alvo, bool correr, float dt);
    Vec3 fleeDirection(const World& world, const Entity& e, const Vec3& de, FaunaInstance& f);
    void stop(World& world, EntityId id);
    void alarm(World& world, const FaunaInstance& origem);
    bool provocado(const Entity& e, const Entity* p, float memoria) const;
    bool hasLineOfSight(const World& world, const Entity& e, const Entity& p) const;

    const FaunaDatabase* fauna_ = nullptr;
    const MobDatabase* mobs_ = nullptr;
    CombatSystem* combat_ = nullptr;
    NpcSystem* npcs_ = nullptr;
    MobSystem* mobsys_ = nullptr;
    DistrictPointFn escolherPonto_;
    std::function<int(const std::string&)> itens_;
    std::function<bool(const Vec3&)> dentro_;
    std::string mundo_ = "eldoria";
    Vec3 seguro_;
    bool temSeguro_ = false;
    Random rng_;
    float tempo_ = 0.0f;
    int luaVista_ = -1;                 // última lua processada (detecta a troca)
    int proximoBando_ = 1;
    std::vector<FaunaInstance> bichos_;
    std::vector<Pendente> pendentes_;
    std::vector<FaunaLunarEvent> eventosLua_;
    std::vector<TameEvent> eventosDoma_;
    TameState doma_;
};

} // namespace warlock
