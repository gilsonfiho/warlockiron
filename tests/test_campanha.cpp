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
    std::string raca, faccao;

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
        log.setEnv(env);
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
        ctx.racaJogador = raca;
        ctx.faccaoJogador = faccao;
        ctx.faccaoNpc = n->faccao;
        DialogueSession s;
        REQUIRE(s.start(*dialogos.find(n->dialogo), ctx));
        for (int passo = 0; passo < 12 && s.active(); ++passo) {
            if (s.opcoes().empty()) break;
            size_t escolha = 0;
            for (size_t i = 0; i < s.opcoes().size(); ++i) {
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
            for (const auto& r : p.recompensa.relacoes) data.faccoes.adjustRelation(r.faccao, faccao, r.valor);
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
        while (!h.ativa().empty() && jogadas.size() < 12) {
            CHECK(h.campanha.current()->id == "ato_1");
            jogadas.push_back(h.joga());
            h.quadro();
        }
        CHECK(jogadas == h.data.campanha.find("ato_1")->missoes);  // cada uma puxa a próxima, sem buraco
        CHECK(h.campanha.current()->id == "ato_2");
        CHECK(h.flags.count("ato_2") == 1);
        CHECK(h.mochila["cartao_acesso_limiar"] == 1);
        CHECK(h.mochila["fragmento_do_rito"] == 1);
        // O Ato II ainda não tem conteúdo: segura o avanço e diz isso ao jogador.
        CHECK(h.campanha.current()->pendente);
        CHECK_FALSE(h.campanha.current()->avisoPendente.empty());
        CHECK_FALSE(h.campanha.update());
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
    while (!h.ativa().empty() && n < 12) {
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

TEST_CASE("Campanha: o Ato I não entrega o mistério do cânone") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    std::string texto;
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
    for (const char* termo : {"terceira vontade", "Entremundo"}) CHECK(texto.find(termo) == std::string::npos);
}
