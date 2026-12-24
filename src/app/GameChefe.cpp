// [chefe] Câmara do Limiar e chefe em fases (issue #88): liga o BossFight (backend) ao mundo,
// ao combate, aos diálogos, ao save e ao desenho. Textos e números vêm de chefes.json.
#include "Game.hpp"

#include <algorithm>
#include <cmath>

#include "campaign/ArenaFx.hpp"

namespace warlock {

namespace ui = fe::ui;

namespace {
constexpr float kEsperaSubida = 9.0f;  // s entre a queda do chefe e a volta à cidade
} // namespace

void Game::enterArena(const BossDef& def) {
    Entity* p = world_.player();
    if (!p) return;
    leaveVehicleForTravel();
    if (p->montaria.ativa()) dismount(world_, *p);
    if (debugShot_.empty()) saveGame(nullptr);  // ponto de retorno: dá para carregar daqui
    voltaPos_ = p->pos;
    arena_ = &def;
    despertado_ = false;
    saidaEm_ = 0.0f;
    p->pos = def.entrada;
    p->vel = Vec3{};
    p->yaw = yawFromDirection(def.nascimento - def.entrada);
    const float m = def.raio;
    world_.setBounds(AABB{{def.centro.x - m, 0.0f, def.centro.z - m}, {def.centro.x + m, 50.0f, def.centro.z + m}});
    combat_.setRespawnPoint(def.entrada, p->yaw);
    if (const NpcDef* n = npcDb_.find(def.npc)) sentinelaId_ = npcs_.spawn(world_, *n, def.centro);
    camera_.reset(*p);
    camera_.setYawPitch(p->yaw, 0.3f);
    atoBanner_.show(def.rotulo, def.titulo, def.texto);
    audio_.play(data_.portais.sounds().instavel);
}

void Game::removeBossEntity(EntityId id) {
    if (id == kInvalidEntity) return;
    if (!mobs_.despawn(world_, npcs_, id)) {  // a Sentinela não é mob
        npcs_.remove(id);
        world_.remove(id);
    }
    characters_.forget(id);
}

void Game::resetFight(float espera) {
    removeBossEntity(chefeId_);
    for (EntityId id : reforcos_) removeBossEntity(id);
    reforcos_.clear();
    chefeId_ = kInvalidEntity;
    luta_.stop();
    impactoT_ = 0.0f;
    chefeEspera_ = espera;
}

void Game::forgetArena() {
    arena_ = nullptr;
    luta_.stop();
    chefeId_ = sentinelaId_ = kInvalidEntity;
    reforcos_.clear();
    despertado_ = false;
    saidaEm_ = impactoT_ = chefeEspera_ = 0.0f;
}

void Game::leaveArena() {
    if (!arena_) return;
    resetFight(0.0f);
    removeBossEntity(sentinelaId_);
    forgetArena();
    world_.setBounds(layout().limites);
    combat_.setRespawnPoint(layout().spawnPoint(), 0.0f);
    if (Entity* p = world_.player()) {
        p->pos = voltaPos_;
        p->vel = Vec3{};
        camera_.reset(*p);
        camera_.setYawPitch(p->yaw, 0.32f);
    }
}

void Game::updateChefe(float dt) {
    Entity* p = world_.player();
    if (!p) return;
    impactoT_ = std::max(0.0f, impactoT_ - dt * 2.5f);
    if (!conversa_.active() && flags_.erase("salvar_agora")) {  // pedido no diálogo antes de descer
        std::string msg;
        saveGame(&msg);
        combatFx_.pushNotice(p->pos, msg, {});
    }
    if (!arena_) {
        for (const BossDef& d : data_.chefes.all()) {
            if (conversa_.active() || !flags_.erase(d.descer) || realm_.traveling() || !p->combate.vivo) continue;
            enterArena(d);
            break;
        }
        return;
    }
    const BossDef& def = *arena_;

    // A parede é redonda: quem passar do raio volta para dentro.
    const float fora = distanceXZ(p->pos, def.centro);
    if (fora > def.raio) {
        const float k = def.raio / fora;
        p->pos.x = def.centro.x + (p->pos.x - def.centro.x) * k;
        p->pos.z = def.centro.z + (p->pos.z - def.centro.z) * k;
    }

    if (saidaEm_ > 0.0f) {  // vitória: um instante no silêncio e o elevador volta
        saidaEm_ -= dt;
        if (saidaEm_ <= 0.0f) {
            leaveArena();
            if (debugShot_.empty()) saveGame(nullptr);
        }
        return;
    }
    if (!conversa_.active() && flags_.erase(def.despertar)) {
        despertado_ = true;
        chefeEspera_ = 0.4f;
        atoBanner_.reset();
        if (const BossVariant* v = def.variant(flags_); v && !v->entrada.empty()) atoBanner_.show(def.rotulo, def.nome, v->entrada);
        removeBossEntity(sentinelaId_);
        sentinelaId_ = kInvalidEntity;
    }
    if (!despertado_) return;

    if (chefeId_ == kInvalidEntity) {
        chefeEspera_ -= dt;
        const MobDef* m = data_.mobs.find(def.mob);
        // A faixa cobre o meio da tela e esconderia os avisos no chão: a luta só começa depois dela.
        if (chefeEspera_ > 0.0f || atoBanner_.showing() || !m || !p->combate.vivo) return;
        chefeId_ = mobs_.spawnMob(world_, npcs_, *m, def.nascimento);
        luta_.start(def, flags_);
        audio_.play(data_.portais.sounds().instavel);
        return;
    }

    Entity* chefe = world_.get(chefeId_);
    if (!chefe || !chefe->combate.vivo) {  // caiu: fim do Ato III
        for (EntityId id : reforcos_) removeBossEntity(id);
        reforcos_.clear();
        luta_.stop();
        despertado_ = false;
        flags_.insert(def.vitoria);
        atoBanner_.show(def.rotulo, def.tituloVitoria, def.textoVitoria);
        // O saque do chefe vai direto para a mochila: o elevador sobe sozinho e nada pode ficar lá embaixo.
        std::vector<uint32_t> caidos;
        for (const GroundItem& g : chao_.all()) {
            if (distanceXZ(g.pos, def.centro) <= def.raio + 3.0f) caidos.push_back(g.id);
        }
        std::vector<fe::LinhaSaque> linhas;
        for (uint32_t id : caidos) coletarDoChao(id, linhas);
        for (uint32_t id : caidos) {  // o que não coube sobe junto e fica onde o jogador volta
            if (const GroundItem* g = chao_.find(id)) {
                const GroundItem sobra = *g;
                chao_.take(id, sobra.qtd);
                chao_.drop(sobra.item, sobra.qtd, voltaPos_, 1.2f, 5.0f);
            }
        }
        if (!linhas.empty()) combatFx_.pushReward(p->pos, "Itens coletados", 0, linhas);
        saidaEm_ = kEsperaSubida;
        return;
    }
    if (!p->combate.vivo) return;  // o Renascer recomeça a luta

    const float vida = chefe->stats.vidaMax > 0.0f ? chefe->stats.vida / chefe->stats.vidaMax : 0.0f;
    for (const BossEvent& ev : luta_.update(dt, vida, chefe->pos, p->pos)) {
        const MobDef* m = data_.mobs.find(def.mob);
        switch (ev.tipo) {
        case BossEvent::Tipo::Fase: {
            const BossPhase& f = def.fases[static_cast<size_t>(ev.fase)];
            if (m) {
                chefe->combate.multDano = data_.mobs.danoNoNivel(*m) * f.dano;
                if (f.velocidade > 0.0f) chefe->velocidade = f.velocidade;
            }
            combatFx_.pushNotice(chefe->pos, f.nome, {f.aviso});
            audio_.play(data_.portais.sounds().instavel);
            std::string reforco = f.reforco.mob;
            if (reforco.empty() && luta_.variant()) reforco = luta_.variant()->reforco;
            if (const MobDef* r = data_.mobs.find(reforco)) {
                const MobDef ajudante = luta_.reinforcement(*r);
                for (int i = 0; i < f.reforco.quantidade; ++i) {
                    const float lado = (i % 2 ? -1.0f : 1.0f) * (4.0f + static_cast<float>(i));
                    const Vec3 pos{def.centro.x + lado, 0.0f, def.centro.z + 5.0f};
                    reforcos_.push_back(mobs_.spawnMob(world_, npcs_, ajudante, pos));
                }
                chefe = world_.get(chefeId_);  // o spawn pode realocar as entidades
                p = world_.player();
                if (!chefe || !p) return;
            }
            break;
        }
        case BossEvent::Tipo::Preparo:
            break;
        case BossEvent::Tipo::Golpe:
            impacto_ = ev.golpe;
            impactoT_ = 1.0f;
            if (ev.golpe.hits(p->pos, p->raio)) {
                combat_.applyAbilityDamage(world_, *chefe, *p, ev.golpe.ataque.dano, "arcano", ev.golpe.ataque.nome);
            }
            break;
        case BossEvent::Tipo::Ajuda:
            if (const BossVariant* v = luta_.variant()) {
                if (v->ajuda == BossAidType::Silencio) {
                    chefe->combate.atordoado = std::max(chefe->combate.atordoado, v->valor);
                    chefe->combate.travaGolpe = std::max(chefe->combate.travaGolpe, v->valor);
                } else {
                    p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + v->valor);
                }
                combatFx_.pushNotice(p->pos, v->aviso, {});
            }
            break;
        }
    }
}

void Game::drawArena() const {
    if (!arena_) return;
    if (const BossStrike* g = luta_.pending()) fe::drawBossTelegraph(*g, 1.0f - g->restante / g->ataque.preparo);
    if (impactoT_ > 0.0f) fe::drawBossImpact(impacto_, impactoT_);
}

void Game::drawBossHud() const {
    const BossPhase* f = luta_.phase();
    const Entity* chefe = world_.get(chefeId_);
    if (!f || !chefe || !chefe->combate.vivo) return;
    const float s = ui::uiScale();
    const float largura = 560.0f * s;
    const float x = (ui::screenW() - largura) * 0.5f;
    const float y = 92.0f * s;
    ui::drawPanel({x - 16.0f * s, y - 40.0f * s, largura + 32.0f * s, 92.0f * s}, ui::cor::Magenta, 0.92f, 12.0f * s);
    ui::textCentered(fonts_.titulo, luta_.def()->nome, ui::screenW() * 0.5f, y - 32.0f * s, 26.0f * s, ui::cor::Texto);
    const float vida = std::clamp(chefe->stats.vida / chefe->stats.vidaMax, 0.0f, 1.0f);
    DrawRectangleRec({x, y, largura, 14.0f * s}, ui::withAlpha(ui::cor::Painel, 1.0f));
    DrawRectangleRec({x, y, largura * vida, 14.0f * s}, ui::cor::Vida);
    for (size_t i = 1; i < luta_.def()->fases.size(); ++i) {  // marcas das próximas fases
        DrawRectangleRec({x + largura * luta_.def()->fases[i].vidaAte, y - 3.0f * s, 2.0f * s, 20.0f * s}, ui::cor::Texto);
    }
    const BossStrike* g = luta_.pending();
    const std::string linha = g ? f->nome + "  ·  " + g->ataque.nome : f->nome;
    ui::textCentered(fonts_.negrito, linha, ui::screenW() * 0.5f, y + 22.0f * s, 18.0f * s,
                     g ? ui::cor::Ambar : ui::cor::TextoFraco);
}

} // namespace warlock
