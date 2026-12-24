#include <doctest/doctest.h>

#include <filesystem>
#include <functional>
#include <map>

#include "campaign/Campaign.hpp"
#include "dialogue/Dialogue.hpp"
#include "npc/Npc.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

Json exemploMissoes() {
    return Json::parse(R"({"missoes": [
      { "id": "m1", "titulo": "M1", "objetivos": [{ "tipo": "falar", "alvo": "npc_a", "descricao": "d" }],
        "recompensa": { "flags": ["m1_feita"] } },
      { "id": "m2", "titulo": "M2", "requisitos": { "flag": "ato_b" },
        "objetivos": [{ "tipo": "falar", "alvo": "npc_b", "descricao": "d" }] }
    ]})");
}

// Três atos: por missão, por flag e um final que pede os dois.
Json exemploCampanha() {
    return Json::parse(R"({"inicial": "a", "atos": [
      { "id": "a", "rotulo": "ATO I", "titulo": "A", "resumo": "r", "faixa": "f", "missoes": ["m1"], "proximo": "b" },
      { "id": "b", "rotulo": "ATO II", "titulo": "B", "resumo": "r", "faixa": "f",
        "avanco": { "flag": ["escolheu", "falou"] }, "ao_entrar": ["ato_b"], "proximo": "c" },
      { "id": "c", "rotulo": "ATO III", "titulo": "C", "resumo": "r", "faixa": "f",
        "missoes": ["m2"], "avanco": { "flag": "fim" }, "proximo": "" }
    ]})");
}

struct Jogo {
    QuestDatabase missoesDb;
    CampaignDatabase db;
    QuestLog missoes;
    std::set<std::string> flags;
    Campaign campanha;

    explicit Jogo(const Json& c = exemploCampanha()) {
        std::vector<std::string> erros;
        REQUIRE(missoesDb.loadFromJson(exemploMissoes(), &erros));
        const bool ok = db.loadFromJson(c, &erros);
        CAPTURE(erros);
        REQUIRE(ok);
        missoes.bind(&missoesDb);
        QuestEnv env;
        env.flags = &flags;
        missoes.setEnv(env);
        campanha.bind(&db, &missoes, &flags);
    }
    void conclui(const std::string& missao, const std::string& npc) {
        REQUIRE(missoes.start(missao));
        missoes.onTalk(npc);
        REQUIRE(missoes.completed(missao));
    }
    std::string ato() const { return campanha.current() ? campanha.current()->id : ""; }
};

// Muda o exemplo e devolve os erros de leitura.
std::vector<std::string> errosCom(const std::function<void(Json&)>& muda) {
    Json j = exemploCampanha();
    muda(j);
    CampaignDatabase db;
    std::vector<std::string> erros;
    CHECK_FALSE(db.loadFromJson(j, &erros));
    CHECK(db.empty());  // dados quebrados nunca viram campanha pela metade
    return erros;
}

} // namespace

TEST_CASE("Campanha: jogo novo entra no ato inicial e avisa a faixa") {
    Jogo j;
    j.campanha.begin();
    CHECK(j.ato() == "a");
    const auto ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == CampaignEvent::Tipo::NovoAto);
    CHECK(ev[0].ato == "a");
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: condição não cumprida segura o ato") {
    Jogo j;
    j.campanha.begin();
    j.campanha.takeEvents();
    CHECK_FALSE(j.campanha.update());
    REQUIRE(j.missoes.start("m1"));  // ativa ainda não basta
    CHECK_FALSE(j.campanha.update());
    CHECK(j.ato() == "a");
    CHECK(j.campanha.completedActs().empty());
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: avança por missão, por flags e termina no ato final") {
    Jogo j;
    j.campanha.begin();
    j.campanha.takeEvents();

    CHECK_FALSE(j.missoes.available("m2"));  // liberada pela flag de entrada do ato b
    j.conclui("m1", "npc_a");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "b");
    CHECK(j.campanha.actCompleted("a"));
    CHECK(j.flags.count("ato_b") == 1);
    CHECK(j.missoes.available("m2"));
    auto ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].ato == "b");

    j.flags.insert("escolheu");
    CHECK_FALSE(j.campanha.update());  // faltava uma das duas flags
    j.flags.insert("falou");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "c");

    j.flags.insert("fim");
    CHECK_FALSE(j.campanha.update());  // flag sem a missão
    j.conclui("m2", "npc_b");
    j.campanha.takeEvents();
    CHECK(j.campanha.update());
    CHECK(j.campanha.finished());
    CHECK(j.campanha.current() == nullptr);
    CHECK(j.campanha.completedActs() == std::vector<std::string>{"a", "b", "c"});
    ev = j.campanha.takeEvents();
    REQUIRE(ev.size() == 1);
    CHECK(ev[0].tipo == CampaignEvent::Tipo::CampanhaConcluida);
    CHECK(ev[0].ato == "c");

    CHECK_FALSE(j.campanha.update());  // concluída: nada mais acontece
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: um avanço por vez, mesmo com vários atos já cumpridos") {
    Jogo j;
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    j.flags.insert({"escolheu", "falou"});
    CHECK(j.campanha.update());
    CHECK(j.ato() == "b");
    CHECK(j.campanha.update());
    CHECK(j.ato() == "c");
}

TEST_CASE("Campanha: ato pendente não avança") {
    Json c = exemploCampanha();
    c["atos"][0]["pendente"] = true;
    Jogo j(c);
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    CHECK(j.campanha.conditionMet(*j.campanha.current()));
    CHECK_FALSE(j.campanha.update());
    CHECK(j.ato() == "a");
}

TEST_CASE("Campanha: validação da estrutura de campanha.json") {
    auto contem = [](const std::vector<std::string>& erros, const std::string& trecho) {
        CAPTURE(erros);
        for (const std::string& e : erros) {
            if (e.find(trecho) != std::string::npos) return true;
        }
        return false;
    };
    CHECK(contem(errosCom([](Json& j) { j["inicial"] = "x"; }), "ato inicial inexistente"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["proximo"] = "x"; }), "ato seguinte inexistente"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][2]["proximo"] = "a"; }), "ciclo"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["proximo"] = "c"; }), "nunca alcançado"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][1]["id"] = "a"; }), "duplicado"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0].erase("titulo"); }), "ato inválido (a)"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0].erase("missoes"); }), "sem missões nem flag"));
    CHECK(contem(errosCom([](Json& j) { j["atos"][0]["missoes"] = 3; }), "ato inválido (a)"));
    CHECK_FALSE(errosCom([](Json& j) { j = Json::array(); }).empty());
}

TEST_CASE("Campanha: validação de missões e flags") {
    Jogo j;
    CHECK(j.db.validateQuests(j.missoesDb));
    std::vector<std::string> erros;
    CHECK_FALSE(j.db.validateQuests(QuestDatabase{}, &erros));
    CHECK(erros.size() == 2);

    erros.clear();
    CHECK(j.db.validateFlags({"escolheu", "falou", "fim"}, &erros));
    CHECK_FALSE(j.db.validateFlags({"escolheu", "fim"}, &erros));
    REQUIRE(erros.size() == 1);
    CHECK(erros[0].find("falou") != std::string::npos);
    CHECK(j.missoesDb.definedFlags() == std::set<std::string>{"m1_feita"});
}

TEST_CASE("Campanha: ato, flags e finais persistem no arquivo de save") {
    Jogo j;
    j.campanha.begin();
    j.conclui("m1", "npc_a");
    REQUIRE(j.campanha.update());
    j.flags.insert("escolheu");
    j.campanha.unlockEnding("final_x");

    SaveData s;
    s.extra["flags"] = Json(std::vector<std::string>(j.flags.begin(), j.flags.end()));
    s.extra["missoes"] = j.missoes.toJson();
    s.extra["campanha"] = j.campanha.toJson();
    const std::string path = (std::filesystem::temp_directory_path() / "warlock_test_campanha.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    const auto lido = readSave(path, &err);
    std::filesystem::remove(path);
    REQUIRE_MESSAGE(lido.has_value(), err);
    CHECK(lido->versao == kSaveVersao);

    Jogo k;
    for (const Json& f : lido->extra["flags"]) k.flags.insert(f.get<std::string>());
    k.missoes.fromJson(lido->extra["missoes"]);
    k.campanha.fromJson(lido->extra["campanha"]);
    CHECK(k.ato() == "b");
    CHECK(k.campanha.actCompleted("a"));
    CHECK(k.flags == j.flags);
    CHECK(k.campanha.endings() == std::set<std::string>{"final_x"});
    CHECK(k.campanha.takeEvents().empty());  // Continuar não repete a faixa
    k.flags.insert("falou");
    CHECK(k.campanha.update());  // e a história segue de onde parou
    CHECK(k.ato() == "c");
}

TEST_CASE("Campanha: campanha concluída continua concluída no save") {
    Jogo j;
    j.campanha.fromJson(Json::parse(R"({"ato":"c","concluidos":["a","b","c"],"concluida":true,"finais":[]})"));
    CHECK(j.campanha.finished());
    CHECK(j.campanha.current() == nullptr);
    CHECK(j.campanha.takeEvents().empty());
}

TEST_CASE("Campanha: saves antigos ou estranhos abrem num ato válido") {
    Jogo j;
    for (const char* salvo : {"null", "[]", "{}", R"({"ato": 7, "concluidos": "x", "concluida": "sim", "finais": [1]})"}) {
        CAPTURE(salvo);
        j.campanha.fromJson(Json::parse(salvo));
        CHECK(j.ato() == "a");
        CHECK(j.campanha.takeEvents().size() == 1);  // vê a faixa do Ato I
    }
    // Ato removido dos dados: volta ao primeiro ainda não concluído.
    j.campanha.fromJson(Json::parse(R"({"ato": "sumiu", "concluidos": ["a", "outro"]})"));
    CHECK(j.ato() == "b");
    CHECK(j.flags.count("ato_b") == 1);
}

TEST_CASE("Campanha: atalho de depuração pula para um ato") {
    Jogo j;
    j.campanha.begin();
    CHECK_FALSE(j.campanha.jumpTo("x"));
    CHECK(j.ato() == "a");
    CHECK(j.campanha.jumpTo("c"));
    CHECK(j.ato() == "c");
    CHECK(j.campanha.completedActs() == std::vector<std::string>{"a", "b"});
    CHECK(j.flags.count("ato_b") == 1);
    CHECK(j.campanha.takeEvents().size() == 1);
}

TEST_CASE("Campanha: campanha.json do jogo é válido") {
    GameData data;
    std::vector<std::string> erros;
    const bool ok = data.loadAll(WARLOCK_TEST_ASSETS, &erros);
    CAPTURE(erros);
    REQUIRE(ok);
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(data.dataPath("dialogos")));
    std::set<std::string> flags = data.missoes.definedFlags();
    const auto dosDialogos = dialogos.definedFlags();
    CHECK(dosDialogos.count("aliado_bosque") == 1);  // definida numa opção
    CHECK(dosDialogos.count("grushna_divida") == 1);  // definida ao entrar num nó
    flags.insert(dosDialogos.begin(), dosDialogos.end());
    CHECK(data.campanha.validateFlags(flags, &erros));

    CHECK(data.campanha.all().size() == 3);
    REQUIRE(data.campanha.find(data.campanha.inicial()));
    CHECK(data.campanha.find(data.campanha.inicial())->rotulo == "ATO I");
}

TEST_CASE("Campanha: prólogo por raça e missão inicial") {
    Json c = exemploCampanha();
    c["atos"][0]["missao_inicial"] = "m1";
    c["prologo"] = Json::parse(R"({"flag": "visto", "titulo": "T",
      "dicas": { "continuar": "c", "comecar": "i", "pular": "p" },
      "abertura": ["um"], "racas": { "orc": ["orc {jogador}, {jogador}"], "elfo": ["elfo"] }, "fecho": ["fim {jogador}"]})");
    Jogo j(c);
    const PrologueDef& p = j.db.prologo();
    CHECK(p.pages("orc", "Zé") == std::vector<std::string>{"um", "orc Zé, Zé", "fim Zé"});
    CHECK(p.pages("elfo", "Zé")[1] == "elfo");
    CHECK(p.pages("orc", "{jogador}").size() == 3);  // nome estranho não trava a troca
    std::vector<std::string> erros;
    CHECK(j.db.validatePrologue({"orc", "elfo"}, &erros));
    CHECK_FALSE(j.db.validatePrologue({"orc", "anao"}, &erros));
    CHECK(erros.size() == 1);

    j.campanha.begin();
    CHECK(j.campanha.prologuePending());
    j.flags.insert("visto");
    CHECK_FALSE(j.campanha.prologuePending());
    CHECK(j.campanha.questToStart() == "m1");
    j.conclui("m1", "npc_a");
    CHECK(j.campanha.questToStart().empty());
    j.flags.erase("visto");
    REQUIRE(j.campanha.update());
    CHECK_FALSE(j.campanha.prologuePending());  // só no ato inicial

    erros.clear();
    c["atos"][0]["missao_inicial"] = "sumiu";
    REQUIRE(j.db.loadFromJson(c, &erros));
    CHECK_FALSE(j.db.validateQuests(j.missoesDb, &erros));
    CHECK_FALSE(errosCom([](Json& e) { e["prologo"] = Json::object(); }).empty());
}

namespace {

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
            for (const auto& i : p.recompensa.itens) mochila[i.item] += i.quantidade;
            for (const auto& r : p.recompensa.relacoes) {
                data.faccoes.adjustRelation(r.faccao, faccao, r.valor);
                reputacao.adjust(r.faccao, r.valor);
            }
        }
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
            case ObjectiveType::Matar: log.onKill(o.alvo); break;
            case ObjectiveType::Coletar: ++mochila[o.alvo]; log.refresh("", 0, 0); break;
            case ObjectiveType::Chegar: log.refresh(o.alvo, 0, 0); break;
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

} // namespace

TEST_CASE("Campanha: o Ato I vai do começo à transição com as sete raças") {
    for (const char* raca : {"humano", "elfo", "anao", "orc", "androide", "robo", "ia_holografica"}) {
        CAPTURE(raca);
        Historia h(raca);
        h.campanha.begin();
        CHECK(h.campanha.prologuePending());
        h.quadro();
        std::vector<std::string> jogadas;
        while (h.campanha.current()->id == "ato_1" && !h.ativa().empty() && jogadas.size() < 12) {
            jogadas.push_back(h.joga());
            h.quadro();
        }
        CHECK(jogadas == h.data.campanha.find("ato_1")->missoes);  // cada uma puxa a próxima, sem buraco
        CHECK(h.campanha.current()->id == "ato_2");
        CHECK(h.flags.count("ato_2") == 1);
        CHECK(h.mochila["cartao_acesso_limiar"] == 1);
        CHECK(h.mochila["fragmento_do_rito"] == 1);
        CHECK(h.ativa() == "duas_portas");  // o Ato II começa sozinho
    }
}

TEST_CASE("Campanha: quem já tinha feito Luz sem Voz não pula o Ato I nem fica preso") {
    Historia h("elfo");
    h.flags = {"ato_1", "aliado_bosque", "raizes_cantam"};
    h.log.fromJson(Json::parse(R"({"estados": {"luz_sem_voz": {"status": "concluida", "progresso": [3, 2, 1]}}})"));
    h.campanha.fromJson(Json::parse(R"({"ato": "ato_1", "concluidos": [], "concluida": false, "finais": []})"));
    CHECK(h.campanha.prologuePending());
    h.quadro();
    CHECK(h.campanha.current()->id == "ato_1");
    size_t n = 0;
    while (h.campanha.current()->id == "ato_1" && !h.ativa().empty() && n < 12) {
        h.joga();
        h.quadro();
        ++n;
    }
    CHECK(n == 5);
    CHECK(h.campanha.current()->id == "ato_2");
}

TEST_CASE("Campanha: RX-90 desfaz a hostilidade de Lethariel") {
    Historia h("anao");
    h.flags.insert("rx90_apresentou");
    h.data.faccoes.adjustRelation("circulo_elfico", h.faccao, -40);
    REQUIRE(h.data.faccoes.attitude("circulo_elfico", h.faccao) == Attitude::Hostil);
    for (int i = 0; i < 5 && h.data.faccoes.attitude("circulo_elfico", h.faccao) == Attitude::Hostil; ++i) h.fala("rx90_jardineiro");
    const int depois = h.data.faccoes.relation("circulo_elfico", h.faccao);
    CHECK(depois > FactionSystem::kLimiarHostil);
    h.fala("rx90_jardineiro");  // sem hostilidade, não há o que somar
    CHECK(h.data.faccoes.relation("circulo_elfico", h.faccao) == depois);
}

TEST_CASE("Campanha: os dois ramos do Ato II chegam ao Ato III com as sete raças") {
    struct Ramo {
        const char* flag;
        const char* outro;
        std::vector<std::string> missoes;
        const char* passe;
        const char* passeOutro;
        const char* prova;
        const char* faccao;
        const char* rival;
    };
    const Ramo ramos[] = {
        {"lado_conselho", "lado_circulo", {"duas_portas", "ordem_de_servico", "registro_que_falta", "silencio_de_servico", "a_mesma_noite"},
         "passe_perimetro", "passe_clareira", "registro_do_desligamento", "conselho_neon", "circulo_elfico"},
        {"lado_circulo", "lado_conselho", {"duas_portas", "paginas_no_osso", "o_que_as_raizes_viram", "sementes_no_concreto", "a_mesma_noite"},
         "passe_clareira", "passe_perimetro", "copia_da_ultima_pagina", "circulo_elfico", "conselho_neon"},
    };
    for (const Ramo& r : ramos) {
        for (const char* raca : {"humano", "elfo", "anao", "orc", "androide", "robo", "ia_holografica"}) {
            CAPTURE(r.flag);
            CAPTURE(raca);
            Historia h(raca);
            h.lado = r.flag;
            h.campanha.begin();
            h.quadro();
            for (int i = 0; i < 12 && h.campanha.current()->id == "ato_1"; ++i) {
                h.joga();
                h.quadro();
            }
            REQUIRE(h.campanha.current()->id == "ato_2");
            const int rivalAntes = h.reputacao.value(r.rival);
            std::vector<std::string> jogadas;
            while (h.campanha.current()->id == "ato_2" && !h.ativa().empty() && jogadas.size() < 12) {
                jogadas.push_back(h.joga());
                h.quadro();
            }
            CHECK(jogadas == r.missoes);  // só o ramo escolhido, sem buraco entre as missões
            CHECK(h.flags.count(r.flag) == 1);
            CHECK(h.flags.count(r.outro) == 0);
            CHECK(h.flags.count(r.passe) == 1);  // acesso à área de um lado só
            CHECK(h.flags.count(r.passeOutro) == 0);
            CHECK(h.mochila[r.prova] == 1);
            CHECK(h.reputacao.value(r.faccao) >= 40);
            CHECK(h.reputacao.value(r.faccao) > h.reputacao.value(r.rival));
            // O outro lado cobra, mesmo depois do salvo-conduto de Mira (+20 no Conselho).
            CHECK(h.reputacao.value(r.rival) <= rivalAntes + 5);
            // A secundária do lado escolhido se abre pela reputação; a do outro, nunca.
            const bool conselho = std::string(r.flag) == "lado_conselho";
            CHECK(h.log.available("selos_vencidos") == conselho);
            CHECK(h.log.available("vigilia_dos_brotos") == !conselho);
            // Ato III: a entrada abre pelo lado escolhido e tudo termina no chefe.
            REQUIRE(h.campanha.current()->id == "ato_3");
            CHECK(h.ativa() == "a_porta_debaixo");
            std::vector<std::string> ato3;
            for (int i = 0; i < 12 && !h.campanha.finished(); ++i) {
                if (h.ativa().empty()) h.fala("mira_santos");  // parou antes de descer: Mira chama de novo
                ato3.push_back(h.joga());
                h.quadro();
            }
            const std::string abertura = conselho ? "ordem_de_abertura" : "raiz_que_desce";
            CHECK(ato3 == std::vector<std::string>{"a_porta_debaixo", abertura, "sob_o_centro_neon", "a_ultima_noite"});
            CHECK(h.flags.count("noite_encerrada") == 1);
            CHECK(h.campanha.finished());
            const ActDef* fim = h.data.campanha.finalAct();
            REQUIRE(fim);
            CHECK(fim->id == "ato_3");
            CHECK_FALSE(fim->avisoConclusao.empty());  // ninguém cai num vazio esperando os finais
        }
    }
}

TEST_CASE("Campanha: quem parou no aviso do Ato II antigo continua de onde estava") {
    Historia h("androide");
    h.flags = {"prologo_visto", "ato_1", "ato_2", "pista_limiar", "pista_rito", "rx90_apresentou"};
    Json estados = Json::object();
    for (const std::string& id : h.data.campanha.find("ato_1")->missoes) {
        estados[id] = {{"status", "concluida"}, {"progresso", Json::array()}};
    }
    h.log.fromJson({{"estados", estados}, {"rastreada", ""}});
    h.campanha.fromJson(Json::parse(R"({"ato": "ato_2", "concluidos": ["ato_1"], "concluida": false, "finais": []})"));
    h.reputacao.fromJson(Json(), h.faccao, h.data.missoes, h.log);
    CHECK(h.reputacao.value("circulo_elfico") == 10);  // refeita por Luz sem Voz
    CHECK(h.reputacao.value("uniao_sintetica") == h.data.reputacao.inicialPropria());
    CHECK(h.reputacao.takeChanges().empty());
    h.quadro();
    CHECK(h.ativa() == "duas_portas");
}

TEST_CASE("Campanha: Mira desfaz a hostilidade do Conselho com quem ainda precisa dele") {
    Historia h("robo");
    h.flags = {"prologo_visto", "ato_1", "ato_2", "salvo_conduto", "lado_conselho"};
    h.data.faccoes.setRelation("conselho_neon", h.faccao, -70);
    for (int i = 0; i < 5 && h.data.faccoes.attitude("conselho_neon", h.faccao) == Attitude::Hostil; ++i) h.fala("mira_santos");
    CHECK(h.data.faccoes.attitude("conselho_neon", h.faccao) != Attitude::Hostil);
}

TEST_CASE("Campanha: os Atos I e II não entregam o mistério do cânone") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    std::string texto;
    QuestDatabase ato2;
    REQUIRE(ato2.loadFile(data.dataPath("missoes/ato_2.json")));
    for (const QuestDef& q : ato2.all()) {
        texto += q.descricao + q.textoConclusao;
        for (const QuestObjective& o : q.objetivos) texto += o.descricao + o.cena.texto;
    }
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(data.dataPath("dialogos")));
    for (const char* id : {"mira_santos", "otavio_brandt", "lethariel", "vesper", "hilda_pedravolt"}) {
        for (const auto& [no, n] : dialogos.find(id)->nos) texto += n.texto;
    }
    for (const RaceDef& r : data.racas.all()) {
        const auto paginas = data.campanha.prologo().pages(r.id, "X");
        CHECK(paginas.size() >= 3);
        for (const std::string& p : paginas) texto += p;
    }
    for (const std::string& id : data.campanha.find("ato_1")->missoes) {
        const QuestDef* q = data.missoes.find(id);
        REQUIRE(q);
        CHECK(q->tipo == MissionKind::Principal);
        texto += q->descricao + q->textoConclusao;
    }
    for (const char* termo : {"terceira vontade", "Entremundo", "entre os mundos", "Chamador", "dragão grande"}) {
        CHECK(texto.find(termo) == std::string::npos);
    }
}

TEST_CASE("Finais: a decisão, o lado e a reputação escolhem o final") {
    GameData data;
    std::vector<std::string> erros;
    const bool ok = data.loadAll(WARLOCK_TEST_ASSETS, &erros);
    CAPTURE(erros);
    REQUIRE(ok);
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(data.dataPath("dialogos")));
    CHECK(dialogos.definedFlags().count(data.finais.flagDecisao()) == 1);

    Reputation rep;
    rep.bind(&data.reputacao);
    rep.reset("cidadaos");
    auto escolhe = [&](std::set<std::string> f) {
        const EndingDef* e = data.finais.choose(f, rep);
        return e ? e->id : std::string();
    };
    CHECK(escolhe({"lado_conselho"}).empty());
    CHECK(escolhe({"decisao_fechar"}) == "porta_fechada");
    CHECK(escolhe({"decisao_manter"}) == "vigilia");
    CHECK(escolhe({"decisao_abrir", "lado_conselho"}) == "porta_arrombada");
    rep.adjust("conselho_neon", 65);
    CHECK(escolhe({"decisao_abrir", "lado_conselho"}) == "duas_margens");
    CHECK(escolhe({"decisao_abrir", "lado_circulo"}) == "porta_arrombada");
    rep.adjust("circulo_elfico", 75);
    CHECK(escolhe({"decisao_abrir", "lado_circulo"}) == "duas_margens");

    const EndingDef* e = data.finais.find("porta_fechada");
    REQUIRE(e);
    const auto base = e->pages({}, "Zé");
    const auto comLado = e->pages({"lado_circulo"}, "Zé");
    CHECK(comLado.size() == base.size() + 1);
    CHECK(base.back().find("Zé") != std::string::npos);
}

TEST_CASE("Finais: os finais vistos passam para o jogo novo") {
    Jogo j;
    j.campanha.begin();
    j.campanha.unlockEnding("vigilia");
    const Json extra{{"campanha", j.campanha.toJson()}};
    CHECK(endingsInSave(extra) == std::set<std::string>{"vigilia"});
    CHECK(endingsInSave(Json::object()).empty());

    Jogo novo;
    novo.campanha.fromJson(Json{{"finais", {"vigilia"}}});
    CHECK(novo.ato() == "a");
    CHECK_FALSE(novo.campanha.finished());
    CHECK(novo.campanha.endings() == std::set<std::string>{"vigilia"});
}

TEST_CASE("Finais: créditos saem das tabelas e das atribuições do CREDITS.md") {
    const auto c = assetCredits(
        "| Pack | Author | Source | License | Files |\n|---|---|---|---|---|\n"
        "| Van | jeremy | https://x.y/z | CC-BY 3.0 (https://c.c/by) | a.glb |\n"
        "| Van | jeremy | https://x.y/z | CC-BY 3.0 (https://c.c/by) | b.glb |\n"
        "| Sons | — | — | CC0 1.0 | c.ogg |\n\ntexto solto\n"
        "Attribution (CC-BY 3.0): \"Van\" (https://x.y/z) by jeremy.\n");
    CHECK(c == std::vector<std::string>{"Van, de jeremy (CC-BY 3.0)", "Sons (CC0 1.0)",
                                        "Attribution (CC-BY 3.0): \"Van\" by jeremy."});
}

TEST_CASE("Finais: a conversa com Mira decide o destino da passagem") {
    for (const auto& [opcao, id] : {std::pair<size_t, const char*>{0, "porta_fechada"}, {1, "vigilia"}, {2, "porta_arrombada"}}) {
        CAPTURE(id);
        Historia h("humano");
        h.flags = {"chamado_calado", "noite_encerrada", "lado_conselho", "verdade_ouvida"};
        DialogueContext ctx;
        ctx.faccoes = &h.data.faccoes;
        ctx.flags = &h.flags;
        ctx.missoes = &h.log;
        ctx.reputacao = &h.reputacao;
        ctx.racaJogador = h.raca;
        ctx.faccaoJogador = h.faccao;
        ctx.faccaoNpc = "conselho_neon";
        DialogueSession s;
        REQUIRE(s.start(*h.dialogos.find("mira_santos"), ctx));
        CHECK(s.node()->id == "depois_do_fim");
        s.escolher(opcao);
        CHECK(h.flags.count("passagem_decidida") == 0);  // ainda falta confirmar
        s.escolher(0);
        CHECK(h.flags.count("passagem_decidida") == 1);
        const EndingDef* e = h.data.finais.choose(h.flags, h.reputacao);
        REQUIRE(e);
        CHECK(e->id == id);
        DialogueSession depois;
        REQUIRE(depois.start(*h.dialogos.find("mira_santos"), ctx));
        CHECK(depois.node()->id == "mundo_livre");
    }
}
