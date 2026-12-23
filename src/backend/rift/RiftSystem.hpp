#pragma once

#include <string>
#include <vector>

#include "core/Random.hpp"
#include "mob/MobSystem.hpp"
#include "rift/Rift.hpp"

namespace warlock {

// Um portal onde uma fenda pode se abrir (posição do centro do anel). A lógica
// dos portais em si (descoberta, viagem) é da #46; a fenda só precisa de onde.
struct RiftSite {
    Vec3 pos;
    std::string distrito;  // nome mostrado no aviso
    int portal = -1;       // índice do portal no mundo atual (o frontend acende o anel)
    bool instavel = false; // portal instável (#46): é o preferido para abrir uma fenda
    bool selado = false;   // portal selado nunca abre fenda
};

// Fenda aberta agora.
struct ActiveRift {
    const RiftDef* def = nullptr;
    RiftSite site;
    float restante = 0.0f;            // s até se fechar sozinha
    std::vector<EntityId> onda;       // mobs da onda e o guardião
    EntityId guardiao = kInvalidEntity;
    int total = 0;                    // tamanho da onda ao abrir
    bool guardiaoAvisado = false;
};

struct RiftEvent {
    enum class Tipo { Abriu, Fechou, Expirou } tipo = Tipo::Abriu;
    const RiftDef* def = nullptr;
    RiftSite site;
    bool temGuardiao = false;
    // Fechou: recompensa (XP e saque sorteado); o Game soma o XP e solta o saque.
    int xp = 0;
    std::vector<DropRoll> itens;
};

// Dirige os eventos de fenda: um timer sorteia quando abrir, escolhe um portal
// longe do jogador, faz nascer uma onda de mobs do outro mundo ao redor dele e
// fecha a fenda quando a onda e o guardião caem (recompensa) ou quando o tempo
// acaba (a onda some). Não conhece raylib. Chamar no passo fixo, depois do
// MobSystem::update.
class RiftSystem {
public:
    explicit RiftSystem(uint64_t seed = 0xF3DA5u) : rng_(seed) {}

    void setData(const RiftDatabase* rifts, const MobDatabase* mobs, const DropDatabase* drops) {
        rifts_ = rifts;
        mobs_ = mobs;
        drops_ = drops;
    }
    void setPity(DropPity* pity) { pity_ = pity; }  // [#95]
    // Mundo atual: só as fendas dele (campo "mundo" em eventos.json) abrem.
    void setRealm(const std::string& mundo) { mundo_ = mundo; }
    const std::string& realm() const { return mundo_; }
    void setSites(std::vector<RiftSite> sites) { sites_ = std::move(sites); }
    const std::vector<RiftSite>& sites() const { return sites_; }
    // Liga ou desliga o sorteio (testes e depuração); fendas abertas continuam.
    void setEnabled(bool on) { habilitado_ = on; }

    // Esquece tudo e rearma o timer da primeira fenda (novo mundo ou novo jogo).
    void reset(uint64_t seed);

    // Abre agora uma fenda específica (testes, depuração e quem quiser disparar o
    // evento). `siteIndex` < 0 sorteia um portal respeitando a distância ao jogador.
    // Retorna false se não há portal, a fenda não existe ou já há o máximo abertas.
    bool open(World& world, MobSystem& mobs, NpcSystem& npcs, const std::string& id, int siteIndex = -1);

    void update(World& world, MobSystem& mobs, NpcSystem& npcs, float dt);

    bool aberta() const { return !ativas_.empty(); }
    const std::vector<ActiveRift>& ativas() const { return ativas_; }
    // Mobs da onda ainda de pé.
    int restantes(const World& world, const ActiveRift& r) const;
    float proximaEm() const { return espera_; }
    int fechadas() const { return fechadas_; }
    void setFechadas(int n) { fechadas_ = n; }

    std::vector<RiftEvent> takeEvents();

private:
    const RiftDef* sortear();
    int escolherSite(const World& world);
    void rearmar();

    const RiftDatabase* rifts_ = nullptr;
    const MobDatabase* mobs_ = nullptr;
    const DropDatabase* drops_ = nullptr;
    DropPity* pity_ = nullptr;
    std::string mundo_ = "nexo";
    std::vector<RiftSite> sites_;
    std::vector<ActiveRift> ativas_;
    std::vector<RiftEvent> eventos_;
    Random rng_;
    float espera_ = 0.0f;
    bool habilitado_ = true;
    int fechadas_ = 0;
};

} // namespace warlock
