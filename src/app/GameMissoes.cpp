// [missoes] Diário e gatilhos das missões (issue #9): liga o QuestLog (backend)
// ao inventário, às flags, ao nível e ao XP, avisa o jogador e paga recompensas.
#include "Game.hpp"

#include <algorithm>
#include <cstdlib>

namespace warlock {

namespace ui = fe::ui;

void Game::initMissoes() {
    missoes_.bind(&data_.missoes);
    QuestEnv env;
    env.flags = &flags_;
    env.nivel = [this] {
        const Entity* p = world_.player();
        return p ? p->progresso.nivel : 1;
    };
    env.contarItem = [this](const std::string& id) { return inventario_.count(id); };
    env.removerItem = [this](const std::string& id, int qtd) { return inventario_.remove(id, qtd); };
    env.portalPerto = [this](const std::string& distrito, float raio) { return portalPerto(distrito, raio); };
    env.naArea = [this](const std::string& id) { return insideArea(id); };
    env.reputacao = [this](const std::string& f) { return reputacao_.value(f); };
    reputacao_.bind(&data_.reputacao);
    missoes_.setEnv(std::move(env));
}

void Game::resetMissoes(const Json& salvo) {
    missoes_.fromJson(salvo);  // nulo ou ausente (saves antigos) = diário vazio
    missoesHud_.reset();
    diarioAberto_ = false;
    missoesVarredura_ = 0.0f;
    // [missoes] WARLOCK_DEBUG_MISSAO=id,id inicia missões ao entrar no jogo (prints).
    if (const char* ids = std::getenv("WARLOCK_DEBUG_MISSAO"); ids && salvo.is_null()) {
        std::string lista = ids;
        for (size_t i = 0; i <= lista.size();) {
            const size_t f = std::min(lista.find(',', i), lista.size());
            missoes_.start(lista.substr(i, f - i));
            i = f + 1;
        }
    }
}

std::string Game::nomeNpc(const std::string& id) const {
    const NpcDef* d = npcDb_.find(id);
    return d ? d->nome : id;
}

std::string Game::nomeDistrito(const std::string& id) const {
    if (const District* d = data_.cidade.findDistrict(id)) return d->nome;
    if (const District* d = data_.eldoria.cidade.findDistrict(id)) return d->nome;
    return id;
}

bool Game::portalPerto(const std::string& distrito, float raio) const {
    const Entity* p = world_.player();
    if (!p || realm_.traveling()) return false;
    for (const PortalInfo& po : portalNet_.realm(realm_.current())) {
        if (distanceXZ(p->pos, po.pos) > raio) continue;
        const District* d = distrito.empty() ? nullptr : layout().districtAt(po.pos);
        if (distrito.empty() || (d && d->id == distrito)) return true;
    }
    return false;
}

// O ponto mais perto que resolve o objetivo atual da missão acompanhada. false = não há o que
// marcar aqui (coletar, abrir telas ou alvo no outro mundo).
bool Game::objectivePoint(Vec3& out) const {
    const Entity* p = world_.player();
    const QuestDef* d = data_.missoes.find(missoes_.tracked());
    if (!p || !d || !missoes_.active(d->id)) return false;
    float melhor = 1e9f;
    const Vec3 aqui = posNoMapa(p->pos);
    auto candidato = [&](const Vec3& v) {
        const Vec3 rua = posNoMapa(v);  // [interiores] alvo dentro de um prédio: marca a porta
        const float dist = distanceXZ(rua, aqui);
        if (dist < melhor) {
            melhor = dist;
            out = rua;
        }
    };
    auto npc = [&](const std::string& id) {
        for (const NpcState& s : npcs_.npcs()) {
            const Entity* e = s.def.id == id ? world_.get(s.entity) : nullptr;
            if (e) candidato(e->pos);
        }
    };
    if (missoes_.ready(d->id)) {
        npc(d->entrega);
        return melhor < 1e9f;
    }
    for (int i : missoes_.currentObjectives(d->id)) {
        const QuestObjective& o = d->objetivos[static_cast<size_t>(i)];
        switch (o.tipo) {
        case ObjectiveType::Falar: npc(o.alvo); break;
        case ObjectiveType::Entregar: npc(o.npc); break;
        case ObjectiveType::Matar:
            for (const Entity& e : world_.entities()) {
                if (e.mobId == o.alvo && e.combate.vivo) candidato(e.pos);
            }
            break;
        case ObjectiveType::Portal:
            for (const PortalInfo& po : portalNet_.realm(realm_.current())) {
                const District* dt = layout().districtAt(po.pos);
                if (o.alvo.empty() || (dt && dt->id == o.alvo)) candidato(po.pos);
            }
            break;
        case ObjectiveType::Chegar:
            if (o.temPosicao) candidato(Vec3{o.x, 0.0f, o.z});
            if (const AreaSite* a = areaSite(o.alvo)) candidato(a->pos);
            for (const Block& b : layout().quarteiroes) {
                if (b.distrito < 0 || b.distrito >= static_cast<int>(layout().distritos.size())) continue;
                if (layout().distritos[static_cast<size_t>(b.distrito)].id == o.alvo) candidato(b.calcada.center());
            }
            break;
        case ObjectiveType::Coletar:
        case ObjectiveType::Abrir:
            break;
        }
    }
    return melhor < 1e9f;
}

void Game::updateMissoes(float dt) {
    const Entity* p = world_.player();
    if (!p) return;
    missoesHud_.update(dt);
    missoesVarredura_ -= dt;
    if (missoesVarredura_ <= 0.0f) {
        missoesVarredura_ = 0.25f;
        const Vec3 aqui = posNoMapa(p->pos);  // [interiores]
        if (p->combate.vivo) missoes_.refresh(distritoAtual_, aqui.x, aqui.z);
    }
    auto aviso = [&](ui::QuestHud::Aviso tipo, const QuestDef& d, const std::string& detalhe) {
        missoesHud_.notify(tipo, d.titulo, detalhe);
        audio_.play(tipo == ui::QuestHud::Aviso::Falha ? "dialogo_opcao" : "nivel");  // [audio]
    };
    for (const QuestEvent& ev : missoes_.takeEvents()) {
        const QuestDef* d = data_.missoes.find(ev.missao);
        if (!d) continue;
        const QuestState* st = missoes_.state(ev.missao);
        std::string detalhe;
        if (ev.objetivo >= 0 && ev.objetivo < static_cast<int>(d->objetivos.size())) {
            const QuestObjective& o = d->objetivos[static_cast<size_t>(ev.objetivo)];
            detalhe = o.descricao;
            if (ev.tipo == QuestEvent::Tipo::Progresso && st && o.quantidade > 1) {
                detalhe += " (" + std::to_string(st->progresso[static_cast<size_t>(ev.objetivo)]) + "/" +
                           std::to_string(o.quantidade) + ")";
            }
        }
        switch (ev.tipo) {
        case QuestEvent::Tipo::Iniciada:
            aviso(ui::QuestHud::Aviso::Iniciada, *d, d->objetivos.front().descricao);
            break;
        case QuestEvent::Tipo::Progresso:
            missoesHud_.notify(ui::QuestHud::Aviso::Objetivo, d->titulo, detalhe);
            break;
        case QuestEvent::Tipo::ObjetivoCompleto:
            aviso(ui::QuestHud::Aviso::Objetivo, *d, detalhe);
            if (const QuestScene& c = d->objetivos[static_cast<size_t>(ev.objetivo)].cena; !c.empty()) {
                atoBanner_.show(c.rotulo, c.titulo, c.texto);  // [campanha] momento da história
                audio_.play(data_.portais.sounds().instavel);
            }
            break;
        case QuestEvent::Tipo::ProntaParaEntrega:
            aviso(ui::QuestHud::Aviso::Pronta, *d, "Volte a " + nomeNpc(d->entrega));
            break;
        case QuestEvent::Tipo::Concluida:
            aviso(ui::QuestHud::Aviso::Concluida, *d, "");
            break;
        case QuestEvent::Tipo::Falhou:
            aviso(ui::QuestHud::Aviso::Falha, *d, "");
            break;
        }
    }
    for (const QuestPayout& pg : missoes_.takePayouts()) {
        Entity* jogador = world_.player();
        if (!jogador) break;
        const QuestReward& r = pg.recompensa;
        const int64_t xp = r.xp >= 0 ? r.xp : data_.progressao.xpMissao(pg.tipo, jogador->progresso.nivel);
        grantXp(xp, "Missão: " + pg.titulo);
        for (const QuestItemReward& it : r.itens) {
            const int coube = inventario_.add(it.item, it.quantidade);
            if (coube < it.quantidade) chao_.drop(it.item, it.quantidade - coube, jogador->pos);  // mochila cheia
            glossario_.discoverItem(it.item);
        }
        for (const QuestRelationReward& rel : r.relacoes) {
            data_.faccoes.adjustRelation(rel.faccao, jogador->faccaoId, rel.valor);
            reputacao_.adjust(rel.faccao, rel.valor);
        }
    }
    notifyReputation();
}

void Game::openDiario() {
    if (!flow_.handle(FlowEvent::Inventario)) return;
    diarioAberto_ = true;
    glossarioAberto_ = false;
    diario_.enter();
    missoes_.onOpen("diario");
    sons_.confirm();
}

ui::QuestScreen::Context Game::diarioContext() const {
    ui::QuestScreen::Context c;
    c.log = &missoes_;
    c.db = &data_.missoes;
    c.data = &data_;
    c.reputacao = &reputacao_;
    if (const ActDef* a = campanha_.current()) {
        c.ato = a->rotulo + "  ·  " + a->titulo;
        c.semMissoes = a->pendente && !a->avisoPendente.empty() ? a->avisoPendente : a->resumo;
    } else if (const ActDef* f = data_.campanha.finalAct(); f && campanha_.finished()) {
        c.ato = f->rotulo + "  ·  " + f->titulo;
        c.semMissoes = flags_.count(data_.finais.flagDecisao()) ? data_.finais.texts().diario : f->avisoConclusao;
    }
    if (const Entity* p = world_.player()) c.nivelJogador = p->progresso.nivel;
    c.nomeNpc = [this](const std::string& id) { return nomeNpc(id); };
    c.nomeDistrito = [this](const std::string& id) { return nomeDistrito(id); };
    return c;
}

void Game::updateDiario(float dt) {
    using Tipo = ui::QuestScreen::Action::Tipo;
    const auto a = diario_.update(dt, diarioContext(), &sons_);
    if (a.tipo == Tipo::Fechar) {
        diarioAberto_ = false;
        flow_.handle(FlowEvent::Inventario);
        sons_.back();
    } else if (a.tipo == Tipo::Acompanhar) {
        missoes_.track(a.missao);
    }
}

ui::QuestHud::Info Game::missoesHudInfo() const {
    ui::QuestHud::Info in;
    const QuestDef* d = data_.missoes.find(missoes_.tracked());
    const QuestState* st = d ? missoes_.state(d->id) : nullptr;
    if (!d || !st || st->status != QuestStatus::Ativa) return in;
    in.titulo = d->titulo;
    in.principal = d->tipo == MissionKind::Principal;
    if (missoes_.ready(d->id)) {
        in.dica = "Volte a " + nomeNpc(d->entrega);
        return in;
    }
    for (int i : missoes_.currentObjectives(d->id)) {
        const QuestObjective& o = d->objetivos[static_cast<size_t>(i)];
        ui::QuestHud::Linha l;
        l.texto = o.descricao;
        const int prog = st->progresso[static_cast<size_t>(i)];
        if (o.quantidade > 1) l.contagem = std::to_string(prog) + "/" + std::to_string(o.quantidade);
        in.objetivos.push_back(std::move(l));
    }
    return in;
}

} // namespace warlock
