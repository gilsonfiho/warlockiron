// A campanha inteira, do prólogo a cada um dos finais, e a conferência de que nada nos dados fica inalcançável (#90).
#include "historia.hpp"

#include <algorithm>

using namespace warlock;

namespace {

const std::vector<std::string> kRacas = {"humano", "elfo", "anao", "orc", "androide", "robo", "ia_holografica"};

void jogaAteOFim(Historia& h) {
    h.campanha.begin();
    h.quadro();
    for (int i = 0; i < 40 && !h.campanha.finished(); ++i) {
        if (h.ativa().empty()) h.fala("mira_santos");
        h.joga();
        h.quadro();
    }
    REQUIRE(h.campanha.finished());
}

// Conversa final com Mira: 0 fecha, 1 mantém, 2 abre a passagem. Devolve o final escolhido.
std::string decide(Historia& h, size_t opcao) {
    DialogueContext ctx;
    ctx.faccoes = &h.data.faccoes;
    ctx.flags = &h.flags;
    ctx.missoes = &h.log;
    ctx.reputacao = &h.reputacao;
    ctx.racaJogador = h.raca;
    ctx.faccaoJogador = h.faccao;
    const NpcDef* mira = h.npcs.find("mira_santos");
    REQUIRE(mira);
    REQUIRE(h.data.faccoes.attitude(mira->faccao, h.faccao) != Attitude::Hostil);
    ctx.faccaoNpc = mira->faccao;
    DialogueSession s;
    REQUIRE(s.start(*h.dialogos.find(mira->dialogo), ctx));
    REQUIRE(s.node()->id == "depois_do_fim");
    s.escolher(opcao);
    s.escolher(0);
    REQUIRE(h.flags.count(h.data.finais.flagDecisao()) == 1);
    const EndingDef* e = h.data.finais.choose(h.flags, h.reputacao);
    REQUIRE(e);
    CHECK_FALSE(e->pages(h.flags, "Rook").empty());
    return e->id;
}

} // namespace

TEST_CASE("Campanha completa: do prólogo a cada final, com as sete raças e os dois lados") {
    std::set<std::string> vistos;
    for (const std::string& raca : kRacas) {
        for (const char* lado : {"lado_conselho", "lado_circulo"}) {
            CAPTURE(raca);
            CAPTURE(lado);
            const bool conselho = std::string(lado) == "lado_conselho";
            // Quem já nasce na facção do lado escolhido tem a confiança dela sem a missão secundária.
            const bool daCasa = raca == (conselho ? "humano" : "elfo");
            const std::string finais[] = {"porta_fechada", "vigilia", daCasa ? "duas_margens" : "porta_arrombada"};
            for (size_t opcao = 0; opcao < 3; ++opcao) {
                Historia h(raca);
                h.lado = lado;
                jogaAteOFim(h);
                const std::string fim = decide(h, opcao);
                CHECK(fim == finais[opcao]);
                vistos.insert(fim);
            }
            // Para os outros, abrir é arrombar, a não ser que façam a missão secundária do lado escolhido.
            Historia h(raca);
            h.lado = lado;
            jogaAteOFim(h);
            const std::string secundaria = conselho ? "selos_vencidos" : "vigilia_dos_brotos";
            REQUIRE(h.log.available(secundaria));
            h.fala(conselho ? "orin_vigia_arcano" : "lethariel");
            REQUIRE(h.log.active(secundaria));
            h.joga();
            const std::string fim = decide(h, 2);
            CHECK(fim == "duas_margens");
            vistos.insert(fim);
        }
    }
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    for (const EndingDef& e : data.finais.all()) {
        CAPTURE(e.id);
        CHECK(vistos.count(e.id) == 1);  // nenhum final fica sem caminho
    }
}

TEST_CASE("Campanha completa: toda missão é alcançável e todo objetivo tem onde ser cumprido") {
    GameData d;
    REQUIRE(d.loadAll(WARLOCK_TEST_ASSETS));
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(d.dataPath("dialogos")));

    // Mobs que o jogador encontra: áreas de spawn e chefes. Itens: saque deles, recompensas e kit.
    std::set<std::string> mobs;
    for (const MobArea& a : d.mobs.areas()) {
        for (const MobAreaEntry& e : a.mobs) mobs.insert(e.mob);
    }
    for (const BossDef& c : d.chefes.all()) mobs.insert(c.mob);
    std::set<std::string> itens;
    for (const std::string& id : mobs) {
        const MobDef* m = d.mobs.find(id);
        REQUIRE(m);
        const auto dele = d.drops.possibleItems(m->drops, mobOriginName(m->origem));
        itens.insert(dele.begin(), dele.end());
    }

    // Ponto fixo: uma missão entra quando as anteriores e as flags que ela pede já podem existir.
    std::set<std::string> flags = dialogos.definedFlags();
    std::set<std::string> feitas;
    for (const ActDef& a : d.campanha.all()) flags.insert(a.aoEntrar.begin(), a.aoEntrar.end());
    for (bool mudou = true; mudou;) {
        mudou = false;
        for (const QuestDef& q : d.missoes.all()) {
            if (feitas.count(q.id)) continue;
            const auto temFlag = [&](const std::string& f) { return flags.count(f) > 0; };
            const auto temMissao = [&](const std::string& m) { return feitas.count(m) > 0; };
            if (!std::all_of(q.requisitos.flags.begin(), q.requisitos.flags.end(), temFlag)) continue;
            if (!std::all_of(q.requisitos.concluidas.begin(), q.requisitos.concluidas.end(), temMissao)) continue;
            feitas.insert(q.id);
            flags.insert(q.aoIniciar.begin(), q.aoIniciar.end());
            flags.insert(q.recompensa.flags.begin(), q.recompensa.flags.end());
            for (const QuestItemReward& i : q.recompensa.itens) itens.insert(i.item);
            mudou = true;
        }
    }
    for (const QuestDef& q : d.missoes.all()) {
        CAPTURE(q.id);
        CHECK(feitas.count(q.id) == 1);
        CHECK(q.requisitos.nivelMin <= d.progressao.nivelMaximo());
        for (const QuestObjective& o : q.objetivos) {
            CAPTURE(o.alvo);
            if (o.tipo == ObjectiveType::Matar) CHECK(mobs.count(o.alvo) == 1);
            if (o.tipo == ObjectiveType::Coletar || o.tipo == ObjectiveType::Entregar) CHECK(itens.count(o.alvo) == 1);
            if (const AreaDef* a = d.areas.find(o.alvo); a && o.tipo == ObjectiveType::Chegar) CHECK(flags.count(a->acesso) == 1);
        }
    }
    // Todo ato tem saída e todo final tem uma condição que os dados conseguem cumprir.
    for (const ActDef& a : d.campanha.all()) {
        CAPTURE(a.id);
        CHECK_FALSE(a.pendente);
        for (const std::string& m : a.missoes) CHECK(feitas.count(m) == 1);
        for (const std::string& f : a.flags) CHECK(flags.count(f) == 1);
    }
    for (const EndingDef& e : d.finais.all()) {
        CAPTURE(e.id);
        CHECK(std::any_of(e.condicoes.begin(), e.condicoes.end(), [&](const EndingCondition& c) {
            return std::all_of(c.flags.begin(), c.flags.end(), [&](const std::string& f) { return flags.count(f) > 0; });
        }));
    }
}
