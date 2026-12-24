#pragma once

// Joga a campanha como o jogo faria (conversas, objetivos, recompensas e XP), sem a parte 3D.
#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "campaign/Campaign.hpp"
#include "dialogue/Dialogue.hpp"
#include "npc/Npc.hpp"
#include "world/GameData.hpp"

namespace warlock {

// Conversa com um NPC como no jogo e segue sempre a primeira opção que faz a história andar.
struct Historia {
    GameData data;
    DialogueRegistry dialogos;
    NpcDatabase npcs;
    QuestLog log;
    std::set<std::string> flags;
    std::map<std::string, int> mochila;
    Campaign campanha;
    Reputation reputacao;
    std::string raca, faccao;
    std::string lado = "lado_conselho";  // o que escolher no Ato II

    // Nível e mochila do jogador em cada abate obrigatório, sem nenhuma luta extra pelo caminho.
    struct Luta {
        std::string ato, missao, mob;
        int nivel;
        std::map<std::string, int> mochila;
    };
    Progress progresso;
    std::set<std::string> distritos = {"centro_neon"};  // onde o jogo começa não dá XP
    std::vector<Luta> lutas;

    explicit Historia(const std::string& r) : raca(r) {
        std::vector<std::string> erros;
        REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS, &erros));
        REQUIRE(dialogos.loadDirectory(data.dataPath("dialogos")));
        REQUIRE(npcs.loadFromFile(data.dataPath("npcs.json")));
        faccao = data.racas.find(r)->faccaoPadrao;
        log.bind(&data.missoes);
        QuestEnv env;
        env.flags = &flags;
        env.contarItem = [this](const std::string& id) { return mochila[id]; };
        env.portalPerto = [](const std::string&, float) { return true; };
        env.naArea = [this](const std::string& id) {
            const AreaDef* a = data.areas.find(id);
            return a && a->visible(flags) && a->open(flags);  // sem o passe, a barreira segura
        };
        env.reputacao = [this](const std::string& f) { return reputacao.value(f); };
        log.setEnv(env);
        reputacao.bind(&data.reputacao);
        reputacao.reset(faccao);
        campanha.bind(&data.campanha, &log, &flags);
    }

    void fala(const std::string& npc) {
        INFO("conversa com " << npc);
        const NpcDef* n = npcs.find(npc);
        REQUIRE(n);
        // Hostil persegue e ataca: a campanha não pode depender dessa conversa.
        REQUIRE(data.faccoes.attitude(n->faccao, faccao) != Attitude::Hostil);
        log.onTalk(npc);
        DialogueContext ctx;
        ctx.faccoes = &data.faccoes;
        ctx.flags = &flags;
        ctx.missoes = &log;
        ctx.reputacao = &reputacao;
        ctx.racaJogador = raca;
        ctx.faccaoJogador = faccao;
        ctx.faccaoNpc = n->faccao;
        DialogueSession s;
        REQUIRE(s.start(*dialogos.find(n->dialogo), ctx));
        for (int passo = 0; passo < 12 && s.active(); ++passo) {
            if (s.opcoes().empty()) break;
            size_t escolha = 0;
            const std::string rota = lado == "lado_conselho" ? "escolha_conselho" : "escolha_circulo";
            for (size_t i = 0; i < s.opcoes().size(); ++i) {
                if (s.node()->opcoes[s.opcoes()[i].indice].proximo == rota) escolha = i;
                for (const DialogueCondition& c : s.node()->opcoes[s.opcoes()[i].indice].condicoes) {
                    if (c.tipo == DialogueCondition::Tipo::MissaoDisponivel) escolha = i;  // pede a missão oferecida
                }
                for (const DialogueAction& a : s.node()->opcoes[s.opcoes()[i].indice].acoes) {
                    if (a.tipo == DialogueAction::Tipo::IniciarMissao || a.tipo == DialogueAction::Tipo::ConcluirMissao) escolha = i;
                }
            }
            s.escolher(escolha);
        }
        paga();
    }
    void paga() {
        for (const QuestPayout& p : log.takePayouts()) {
            ganhaXp(p.recompensa.xp >= 0 ? p.recompensa.xp : data.progressao.xpMissao(p.tipo, progresso.nivel));
            for (const auto& i : p.recompensa.itens) mochila[i.item] += i.quantidade;
            for (const auto& r : p.recompensa.relacoes) {
                data.faccoes.adjustRelation(r.faccao, faccao, r.valor);
                reputacao.adjust(r.faccao, r.valor);
            }
        }
    }
    // XP como em Game::grantXp, com a passiva da raça.
    void ganhaXp(int64_t xp) {
        const float mult = data.habilidades.passives(raca, progresso.nivel).multXp;
        addXp(progresso, std::llround(static_cast<double>(xp) * mult), data.progressao, raca);
    }
    void mata(const std::string& mob) {
        const MobDef* m = data.mobs.find(mob);
        REQUIRE(m);
        lutas.push_back({campanha.current() ? campanha.current()->id : "", ativa(), mob, progresso.nivel, mochila});
        ganhaXp(std::llround(static_cast<double>(m->xp) * data.progressao.multiplicadorAbate(m->nivel, progresso.nivel)));
        log.onKill(mob);
        for (const BossDef& c : data.chefes.all()) {
            if (c.mob == mob) flags.insert(c.vitoria);  // como em Game::updateChefe
        }
    }
    void chega(const std::string& lugar) {
        const bool distrito = data.cidade.findDistrict(lugar) || data.eldoria.cidade.findDistrict(lugar);
        if (distrito && distritos.insert(lugar).second) {
            ganhaXp(data.progressao.xpDescoberta(DiscoveryKind::Distrito, progresso.nivel));
        }
        log.refresh(lugar, 0, 0);
    }
    // Um quadro de campanha, como em Game::updateCampanha.
    void quadro() {
        campanha.update();
        const std::string inicial = campanha.questToStart();
        if (!inicial.empty()) log.start(inicial);
    }
    std::string ativa() const {
        const auto ids = log.activeIds();
        return ids.empty() ? "" : ids.front();
    }
    // Cumpre os objetivos da missão ativa e a entrega. Devolve a missão jogada.
    std::string joga() {
        const std::string id = ativa();
        INFO("missão " << id);
        const QuestDef* q = data.missoes.find(id);
        REQUIRE(q);
        for (int guarda = 0; guarda < 30 && log.active(id) && !log.ready(id); ++guarda) {
            const QuestObjective& o = q->objetivos[static_cast<size_t>(log.currentObjectives(id).front())];
            switch (o.tipo) {
            case ObjectiveType::Falar: fala(o.alvo); break;
            case ObjectiveType::Matar: mata(o.alvo); break;
            case ObjectiveType::Coletar: ++mochila[o.alvo]; log.refresh("", 0, 0); break;
            case ObjectiveType::Chegar: chega(o.alvo); break;
            case ObjectiveType::Portal: log.refresh("", 0, 0); break;
            case ObjectiveType::Abrir: log.onOpen(o.alvo); break;
            case ObjectiveType::Entregar: break;
            }
        }
        if (log.active(id)) fala(q->entrega);
        paga();
        CHECK(log.completed(id));
        return id;
    }
};

} // namespace warlock
