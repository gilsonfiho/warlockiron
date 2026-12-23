#include <doctest/doctest.h>

#include <set>

#include "dialogue/Dialogue.hpp"
#include "npc/Npc.hpp"
#include "quest/Quest.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {

GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

// Duas missões de teste: uma sequencial com todos os tipos de objetivo e uma
// livre que depende da primeira.
Json exemploMissoes() {
    return Json::parse(R"({"missoes": [
      { "id": "a", "titulo": "Missão A", "descricao": "d", "distrito": "centro_neon", "entrega": "npc_x",
        "requisitos": { "nivel_min": 2, "flag": "liberou" },
        "ao_iniciar": ["a_iniciada"],
        "falha_se_flag": ["traiu"], "ao_falhar": ["a_falhou"],
        "objetivos": [
          { "tipo": "falar", "alvo": "npc_y", "descricao": "fala" },
          { "tipo": "matar", "alvo": "mob_m", "quantidade": 2, "descricao": "mata" },
          { "tipo": "coletar", "alvo": "item_i", "quantidade": 2, "descricao": "coleta" },
          { "tipo": "entregar", "alvo": "item_i", "quantidade": 2, "npc": "npc_z", "descricao": "entrega" },
          { "tipo": "chegar", "alvo": "bosque", "descricao": "chega" }
        ],
        "recompensa": { "xp": 77, "itens": [{ "item": "item_r", "quantidade": 2 }],
                        "relacoes": [{ "faccao": "f", "valor": 4 }], "flags": ["a_feita"] } },
      { "id": "b", "titulo": "Missão B", "tipo": "principal", "ordem": "livre",
        "requisitos": { "missao_concluida": "a" },
        "objetivos": [
          { "tipo": "matar", "alvo": "mob_m", "descricao": "mata" },
          { "tipo": "chegar", "posicao": [10, 20], "raio": 5, "descricao": "vai" },
          { "tipo": "falar", "alvo": "npc_y", "opcional": true, "descricao": "extra" }
        ] }
    ]})");
}

struct Mundo {
    QuestDatabase db;
    QuestLog log;
    std::set<std::string> flags;
    int nivel = 5;
    std::map<std::string, int> mochila;
    Mundo() {
        std::vector<std::string> erros;
        REQUIRE(db.loadFromJson(exemploMissoes(), &erros));
        log.bind(&db);
        QuestEnv env;
        env.flags = &flags;
        env.nivel = [this] { return nivel; };
        env.contarItem = [this](const std::string& id) { return mochila[id]; };
        env.removerItem = [this](const std::string& id, int n) {
            const int tira = std::min(n, mochila[id]);
            mochila[id] -= tira;
            return tira;
        };
        log.setEnv(env);
        flags.insert("liberou");
    }
};

bool tem(const std::vector<QuestEvent>& v, QuestEvent::Tipo t, const std::string& id = "") {
    for (const QuestEvent& e : v) {
        if (e.tipo == t && (id.empty() || e.missao == id)) return true;
    }
    return false;
}
} // namespace

TEST_CASE("missoes: carrega o JSON e rejeita missões inválidas") {
    QuestDatabase db;
    std::vector<std::string> erros;
    CHECK(db.loadFromJson(exemploMissoes(), &erros));
    CHECK(db.size() == 2);
    CHECK(db.find("a")->objetivos.size() == 5);
    CHECK(db.find("b")->tipo == MissionKind::Principal);
    CHECK_FALSE(db.find("b")->sequencial);

    QuestDatabase ruim;
    erros.clear();
    CHECK_FALSE(ruim.loadFromJson(Json::parse(R"({"missoes": [
        { "id": "x", "titulo": "t", "objetivos": [] },
        { "id": "y", "titulo": "t", "objetivos": [{ "tipo": "voar", "descricao": "d" }] },
        { "id": "z", "titulo": "t", "objetivos": [{ "tipo": "entregar", "alvo": "i", "descricao": "d" }] },
        { "id": "ok", "titulo": "t", "objetivos": [{ "tipo": "falar", "alvo": "n", "descricao": "d" }] },
        { "id": "ok", "titulo": "t", "objetivos": [{ "tipo": "falar", "alvo": "n", "descricao": "d" }] }
    ]})"), &erros));
    CHECK(ruim.size() == 1);  // só a primeira "ok"
    CHECK(erros.size() == 4);
}

TEST_CASE("missoes: máquina de estados e requisitos") {
    Mundo m;
    CHECK(m.log.status("a") == QuestStatus::NaoIniciada);
    CHECK(m.log.available("a"));
    CHECK_FALSE(m.log.available("b"));  // depende de "a"
    m.nivel = 1;
    CHECK_FALSE(m.log.available("a"));  // nível mínimo 2
    CHECK_FALSE(m.log.start("a"));
    m.nivel = 3;
    m.flags.erase("liberou");
    CHECK_FALSE(m.log.available("a"));  // flag exigida
    m.flags.insert("liberou");

    REQUIRE(m.log.start("a"));
    CHECK(m.log.status("a") == QuestStatus::Ativa);
    CHECK(m.flags.count("a_iniciada"));
    CHECK_FALSE(m.log.start("a"));  // já iniciada
    CHECK_FALSE(m.log.available("a"));
    CHECK(tem(m.log.takeEvents(), QuestEvent::Tipo::Iniciada, "a"));
    CHECK(m.log.tracked() == "a");
    CHECK_FALSE(m.log.start("inexistente"));
}

TEST_CASE("missoes: objetivos sequenciais, progresso e entrega") {
    Mundo m;
    REQUIRE(m.log.start("a"));
    m.log.takeEvents();

    // Só o primeiro objetivo aceita progresso: matar e falar com outros NPCs não contam ainda.
    m.log.onKill("mob_m");
    m.log.onTalk("npc_z");
    CHECK(m.log.state("a")->progresso == std::vector<int>{0, 0, 0, 0, 0});
    CHECK(m.log.currentObjectives("a") == std::vector<int>{0});

    m.log.onTalk("npc_y");  // falar
    auto ev = m.log.takeEvents();
    CHECK(tem(ev, QuestEvent::Tipo::ObjetivoCompleto));
    CHECK(m.log.currentObjectives("a") == std::vector<int>{1});

    m.log.onKill("mob_m");
    ev = m.log.takeEvents();
    CHECK(tem(ev, QuestEvent::Tipo::Progresso));
    CHECK_FALSE(tem(ev, QuestEvent::Tipo::ObjetivoCompleto));
    m.log.onKill("mob_outro");  // alvo errado
    m.log.onKill("mob_m");
    CHECK(tem(m.log.takeEvents(), QuestEvent::Tipo::ObjetivoCompleto));
    m.log.onKill("mob_m");  // além do necessário não passa da quantidade
    CHECK(m.log.state("a")->progresso[1] == 2);

    // Coletar conta a mochila no refresh.
    m.mochila["item_i"] = 1;
    m.log.refresh("", 0, 0);
    CHECK(m.log.state("a")->progresso[2] == 1);
    m.mochila["item_i"] = 5;
    m.log.refresh("", 0, 0);
    CHECK(m.log.state("a")->progresso[2] == 2);  // limitado à quantidade

    // Entregar consome os itens ao falar com o destinatário (e só com ele).
    m.log.onTalk("npc_y");
    CHECK(m.mochila["item_i"] == 5);
    m.log.onTalk("npc_z");
    CHECK(m.mochila["item_i"] == 3);
    CHECK(m.log.state("a")->progresso[3] == 2);

    // Chegar por distrito; distrito errado não vale.
    m.log.refresh("centro_neon", 0, 0);
    CHECK(m.log.state("a")->progresso[4] == 0);
    CHECK_FALSE(m.log.ready("a"));
    m.log.refresh("bosque", 0, 0);
    CHECK(m.log.ready("a"));
    CHECK(m.log.status("a") == QuestStatus::Ativa);  // espera a entrega a npc_x
    CHECK(tem(m.log.takeEvents(), QuestEvent::Tipo::ProntaParaEntrega, "a"));
    CHECK(m.log.takePayouts().empty());

    // Concluir paga e define as flags de recompensa.
    CHECK(m.log.complete("a"));
    CHECK(m.log.completed("a"));
    CHECK(m.flags.count("a_feita"));
    const auto pg = m.log.takePayouts();
    REQUIRE(pg.size() == 1);
    CHECK(pg[0].missao == "a");
    CHECK(pg[0].recompensa.xp == 77);
    CHECK(pg[0].recompensa.itens.size() == 1);
    CHECK(tem(m.log.takeEvents(), QuestEvent::Tipo::Concluida, "a"));
    CHECK_FALSE(m.log.complete("a"));  // não paga duas vezes
    CHECK(m.log.takePayouts().empty());
    CHECK(m.log.tracked().empty());
}

TEST_CASE("missoes: entregar não consome sem itens suficientes e encadeia na mesma conversa") {
    QuestDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({"id": "c", "titulo": "C", "objetivos": [
        { "tipo": "falar", "alvo": "n", "descricao": "f" },
        { "tipo": "entregar", "alvo": "i", "quantidade": 2, "npc": "n", "descricao": "e" }]})")));
    QuestLog log;
    std::map<std::string, int> mochila{{"i", 1}};
    QuestEnv env;
    env.contarItem = [&](const std::string& id) { return mochila[id]; };
    env.removerItem = [&](const std::string& id, int n) { mochila[id] -= n; return n; };
    log.bind(&db);
    log.setEnv(env);
    REQUIRE(log.start("c"));
    log.onTalk("n");  // falar completo, entregar sem itens suficientes
    CHECK(mochila["i"] == 1);
    CHECK(log.state("c")->progresso == std::vector<int>{1, 0});
    mochila["i"] = 2;
    log.onTalk("n");  // agora entrega; sem "entrega" definida, conclui sozinha
    CHECK(mochila["i"] == 0);
    CHECK(log.completed("c"));
}

TEST_CASE("missoes: ordem livre, posição e objetivo opcional") {
    Mundo m;
    m.log.start("a");
    // Conclui "a" na marra para liberar "b".
    m.log.onTalk("npc_y");
    m.log.onKill("mob_m");
    m.log.onKill("mob_m");
    m.mochila["item_i"] = 2;
    m.log.refresh("", 0, 0);
    m.log.onTalk("npc_z");
    m.log.refresh("bosque", 0, 0);
    REQUIRE(m.log.complete("a"));
    REQUIRE(m.log.available("b"));
    REQUIRE(m.log.start("b"));
    m.log.takeEvents();

    CHECK(m.log.currentObjectives("b") == std::vector<int>{0, 1, 2});  // livre: tudo aceita progresso
    m.log.refresh("", 30, 30);  // longe da posição
    CHECK(m.log.state("b")->progresso[1] == 0);
    m.log.refresh("", 12, 21);  // dentro do raio 5 de (10, 20)
    CHECK(m.log.state("b")->progresso[1] == 1);
    CHECK_FALSE(m.log.completed("b"));
    m.log.onKill("mob_m");
    // O opcional (falar com npc_y) não bloqueia a conclusão; sem "entrega" ela é automática.
    CHECK(m.log.completed("b"));
    CHECK(m.log.takePayouts().size() == 2);  // "a" não foi recolhida antes, então "a" e "b"
}

TEST_CASE("missoes: falha por flag e por ação") {
    Mundo m;
    m.log.start("a");
    m.log.takeEvents();
    m.flags.insert("traiu");
    m.log.refresh("", 0, 0);
    CHECK(m.log.failed("a"));
    CHECK(m.flags.count("a_falhou"));
    CHECK(tem(m.log.takeEvents(), QuestEvent::Tipo::Falhou, "a"));
    CHECK_FALSE(m.log.available("a"));  // falha é definitiva
    CHECK_FALSE(m.log.start("a"));
    m.log.onTalk("npc_y");  // missão falha não avança
    CHECK(m.log.state("a")->progresso[0] == 0);
    CHECK_FALSE(m.log.fail("a"));
}

TEST_CASE("missoes: save e carga preservam estado e ignoram missões removidas") {
    Mundo m;
    m.log.start("a");
    m.log.onTalk("npc_y");
    m.log.onKill("mob_m");
    const Json j = m.log.toJson();

    QuestLog outro;
    outro.bind(&m.db);
    outro.fromJson(j);
    CHECK(outro.active("a"));
    CHECK(outro.state("a")->progresso == m.log.state("a")->progresso);
    CHECK(outro.tracked() == "a");

    Json velho = j;
    velho["estados"]["removida"] = {{"status", "ativa"}, {"progresso", {1}}};
    velho["estados"]["a"]["progresso"] = {1};  // save de uma versão com menos objetivos
    outro.fromJson(velho);
    CHECK(outro.status("removida") == QuestStatus::NaoIniciada);
    CHECK(outro.state("a")->progresso.size() == 5);

    outro.fromJson(Json());  // save sem o campo (versões antigas)
    CHECK(outro.status("a") == QuestStatus::NaoIniciada);
    outro.fromJson(Json::parse(R"({"estados": 3})"));
    CHECK(outro.activeIds().empty());
}

TEST_CASE("missoes: o estado atravessa o arquivo de save") {
    Mundo m;
    m.log.start("a");
    SaveData s;
    s.extra["missoes"] = m.log.toJson();
    const SaveData volta = saveFromJson(saveToJson(s));
    QuestLog outro;
    outro.bind(&m.db);
    outro.fromJson(volta.extra.value("missoes", Json()));
    CHECK(outro.active("a"));
    // Save antigo, sem o campo: abre sem missões.
    SaveData antigo = saveFromJson(saveToJson(SaveData{}));
    outro.fromJson(antigo.extra.value("missoes", Json()));
    CHECK(outro.activeIds().empty());
}

TEST_CASE("missoes: diálogos oferecem, avançam e concluem missões") {
    Mundo m;
    DialogueRegistry reg;
    REQUIRE(reg.loadFromJson(Json::parse(R"({
      "id": "d", "inicio": "a",
      "entradas": [{ "no": "pronta", "condicoes": [{ "missao_pronta": "p" }] }],
      "nos": {
        "a": { "texto": "Oi", "opcoes": [
          { "texto": "Aceitar", "condicoes": [{ "missao_disponivel": "p" }], "acoes": [{ "iniciar_missao": "p" }], "proximo": "fim" },
          { "texto": "Lembrete", "condicoes": [{ "missao_ativa": "p" }], "proximo": "fim" }
        ]},
        "pronta": { "texto": "Valeu", "opcoes": [
          { "texto": "Receber", "acoes": [{ "concluir_missao": "p" }], "proximo": "fim" }] }
      }})")));
    QuestDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({"id": "p", "titulo": "P", "entrega": "n",
        "objetivos": [{ "tipo": "matar", "alvo": "m", "descricao": "x" }]})")));
    QuestLog log;
    log.bind(&db);
    DialogueContext ctx;
    ctx.missoes = &log;
    DialogueSession s;
    REQUIRE(s.start(*reg.find("d"), ctx));
    REQUIRE(s.opcoes().size() == 1);  // só "Aceitar": a missão ainda não está ativa
    CHECK(s.opcoes()[0].texto == "Aceitar");
    s.escolher(0);
    CHECK(log.active("p"));

    REQUIRE(s.start(*reg.find("d"), ctx));
    CHECK(s.opcoes()[0].texto == "Lembrete");  // agora só o lembrete
    log.onKill("m");
    CHECK(log.ready("p"));
    REQUIRE(s.start(*reg.find("d"), ctx));  // entrada "pronta"
    CHECK(s.texto() == "Valeu");
    s.escolher(0);
    CHECK(log.completed("p"));

    DialogueContext sem;  // sem diário: condições de missão são falsas e ações não fazem nada
    CHECK_FALSE(checkConditions(reg.find("d")->nos.at("a").opcoes[0].condicoes, sem));
    DialogueAction a;
    a.tipo = DialogueAction::Tipo::IniciarMissao;
    a.alvo = "p";
    applyAction(a, sem);
}

TEST_CASE("missoes: dados do jogo são consistentes") {
    const GameData& d = data();
    REQUIRE(d.missoes.size() >= 3);
    NpcDatabase npcs;
    REQUIRE(npcs.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/npcs.json"));
    DialogueRegistry dialogos;
    REQUIRE(dialogos.loadDirectory(std::string(WARLOCK_TEST_ASSETS) + "/data/dialogos"));

    std::set<std::string> distritos;
    for (const auto& q : d.missoes.all()) {
        INFO("missão " << q.id);
        CHECK_FALSE(q.titulo.empty());
        CHECK_FALSE(q.descricao.empty());
        CHECK((d.cidade.findDistrict(q.distrito) != nullptr || d.eldoria.cidade.findDistrict(q.distrito) != nullptr));  // [eldoria] ou região de Eldoria
        distritos.insert(q.distrito);
        if (!q.entrega.empty()) CHECK(npcs.find(q.entrega) != nullptr);
        for (const auto& o : q.objetivos) {
            CHECK_FALSE(o.descricao.empty());
            if (o.tipo == ObjectiveType::Falar) CHECK(npcs.find(o.alvo) != nullptr);
            if (o.tipo == ObjectiveType::Entregar) CHECK(npcs.find(o.npc) != nullptr);
            if ((o.tipo == ObjectiveType::Chegar || o.tipo == ObjectiveType::Portal) && !o.alvo.empty()) {
                CHECK((d.cidade.findDistrict(o.alvo) != nullptr || d.eldoria.cidade.findDistrict(o.alvo) != nullptr ||
                       d.areas.find(o.alvo) != nullptr));  // [areas]
            }
        }
        for (const auto& c : q.requisitos.concluidas) CHECK(d.missoes.find(c) != nullptr);
    }
    CHECK(distritos.size() >= 3);  // uma missão por distrito, pelo menos

    // Toda missão citada num diálogo existe, e toda missão tem quem a ofereça no diálogo.
    std::set<std::string> oferecidas;
    for (const NpcDef& npc : npcs.all()) {
        const DialogueDef* def = dialogos.find(npc.dialogo.empty() ? npc.id : npc.dialogo);
        if (!def) continue;
        for (const auto& [id, no] : def->nos) {
            for (const auto& op : no.opcoes) {
                for (const auto& a : op.acoes) {
                    if (a.tipo == DialogueAction::Tipo::IniciarMissao) {
                        CHECK(d.missoes.find(a.alvo) != nullptr);
                        oferecidas.insert(a.alvo);
                    }
                    if (a.tipo == DialogueAction::Tipo::ConcluirMissao) CHECK(d.missoes.find(a.alvo) != nullptr);
                }
                for (const auto& c : op.condicoes) {
                    if (c.tipo >= DialogueCondition::Tipo::MissaoDisponivel) {
                        for (const auto& v : c.valores) CHECK(d.missoes.find(v) != nullptr);
                    }
                }
            }
        }
    }
    for (const ActDef& a : d.campanha.all()) oferecidas.insert(a.missaoInicial);  // começa sozinha com o ato
    for (const auto& q : d.missoes.all()) CHECK(oferecidas.count(q.id) == 1);
}

TEST_CASE("missoes: as missões de exemplo são jogáveis do início ao fim") {
    GameData& d = data();
    for (const auto& q : d.missoes.all()) {
        INFO("missão " << q.id);
        QuestLog log;
        std::set<std::string> flags;
        std::map<std::string, int> mochila;
        QuestEnv env;
        env.flags = &flags;
        env.nivel = [] { return 20; };
        env.contarItem = [&](const std::string& id) { return mochila[id]; };
        env.removerItem = [&](const std::string& id, int n) { mochila[id] -= n; return n; };
        env.portalPerto = [](const std::string&, float) { return true; };
        env.reputacao = [](const std::string&) { return 100; };
        log.bind(&d.missoes);
        log.setEnv(env);
        // Pré-requisitos já cumpridos, como num save.
        Json antes = {{"estados", Json::object()}};
        for (const auto& c : q.requisitos.concluidas) antes["estados"][c] = {{"status", "concluida"}};
        log.fromJson(antes);
        flags.insert(q.requisitos.flags.begin(), q.requisitos.flags.end());
        REQUIRE(log.start(q.id));
        for (size_t guarda = 0; guarda < 100 && log.active(q.id) && !log.ready(q.id); ++guarda) {
            for (int i : log.currentObjectives(q.id)) {
                const QuestObjective& o = q.objetivos[static_cast<size_t>(i)];
                switch (o.tipo) {
                case ObjectiveType::Falar: log.onTalk(o.alvo); break;
                case ObjectiveType::Entregar: mochila[o.alvo] += o.quantidade; log.onTalk(o.npc); break;
                case ObjectiveType::Matar: for (int k = 0; k < o.quantidade; ++k) log.onKill(o.alvo); break;
                case ObjectiveType::Coletar: mochila[o.alvo] += o.quantidade; log.refresh("", 0, 0); break;
                case ObjectiveType::Chegar: log.refresh(o.alvo, o.x, o.z); break;
                case ObjectiveType::Abrir: log.onOpen(o.alvo); break;
                case ObjectiveType::Portal: log.refresh("", 0, 0); break;
                }
            }
        }
        if (!q.entrega.empty()) {
            REQUIRE(log.ready(q.id));
            CHECK(log.complete(q.id));
        }
        CHECK(log.completed(q.id));
    }
}

TEST_CASE("missoes: objetivos de abrir tela e de portal, com cena") {
    QuestDatabase db;
    std::vector<std::string> erros;
    REQUIRE(db.loadFromJson(Json::parse(R"({"id": "t", "titulo": "T", "objetivos": [
        { "tipo": "abrir", "alvo": "inventario", "descricao": "i" },
        { "tipo": "abrir", "alvo": "glossario", "descricao": "g" },
        { "tipo": "portal", "alvo": "centro", "raio": 5, "descricao": "p",
          "cena": { "rotulo": "R", "titulo": "Pulso", "texto": "x" } }]})"), &erros));
    std::string perto;
    QuestEnv env;
    env.portalPerto = [&](const std::string& distrito, float raio) {
        CHECK(raio == doctest::Approx(5.0f));
        return distrito == perto;
    };
    QuestLog log;
    log.bind(&db);
    log.setEnv(env);
    log.onOpen("inventario");  // missão parada: nada acontece
    REQUIRE(log.start("t"));
    log.onOpen("glossario");  // fora da ordem não conta
    CHECK(log.currentObjectives("t") == std::vector<int>{0});
    log.onOpen("inventario");
    log.onOpen("glossario");
    CHECK(log.currentObjectives("t") == std::vector<int>{2});
    perto = "bosque";
    log.refresh("centro", 0, 0);  // no distrito, mas longe do portal certo
    CHECK(log.active("t"));
    perto = "centro";
    log.refresh("centro", 0, 0);
    CHECK(log.completed("t"));
    CHECK(db.find("t")->objetivos[2].cena.titulo == "Pulso");
    CHECK(db.find("t")->objetivos[0].cena.empty());

    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"id": "r", "titulo": "R",
        "objetivos": [{ "tipo": "abrir", "alvo": "geladeira", "descricao": "x" }]})"), &erros));
}
