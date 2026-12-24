#include <doctest/doctest.h>

#include <set>

#include "dialogue/Dialogue.hpp"
#include "npc/Npc.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const std::string kAssets = WARLOCK_TEST_ASSETS;

Json exemplo() {
    return Json::parse(R"({
      "id": "teste", "inicio": "a",
      "entradas": [
        { "no": "hostil", "condicoes": [{ "atitude": "hostil" }] },
        { "no": "orc", "condicoes": [{ "raca_jogador": ["orc", "anao"] }] }
      ],
      "nos": {
        "a": { "texto": "Olá, {jogador}. Sou {npc}.", "opcoes": [
          { "texto": "Segredo", "condicoes": [{ "flag": "sabe" }], "proximo": "b" },
          { "texto": "Ajudar", "acoes": [{ "ajustar_relacao": 50 }, { "definir_flag": "ajudou" }], "proximo": "b" },
          { "texto": "Tchau" }
        ]},
        "b": { "falante": "jogador", "texto": "Fim." },
        "hostil": { "texto": "Some.", "opcoes": [{ "texto": "Ok", "proximo": "fim" }] },
        "orc": { "texto": "Irmão!", "opcoes": [{ "texto": "Oi", "proximo": "a" }] }
      }
    })");
}

struct Fixture {
    FactionSystem fac;
    std::set<std::string> flags;
    DialogueContext ctx;
    Fixture() {
        fac.loadFromJson(Json::parse(R"({"faccoes":[{"id":"x"},{"id":"y"},{"id":"z"}],
            "relacoes":[{"a":"x","b":"y","valor":-50}]})"));
        ctx.faccoes = &fac;
        ctx.flags = &flags;
        ctx.nomeJogador = "Rook";
        ctx.racaJogador = "humano";
        ctx.faccaoJogador = "z";
        ctx.nomeNpc = "Kael";
        ctx.faccaoNpc = "x";
    }
};
} // namespace

TEST_CASE("Carrega npcs.json com 2 NPCs por raça nos 3 distritos") {
    NpcDatabase db;
    std::string err;
    REQUIRE_MESSAGE(db.loadFromFile(kAssets + "/data/npcs.json", &err), err);
    CHECK(db.size() >= 14);
    GameData data;
    REQUIRE(data.loadAll(kAssets));
    for (const auto& r : data.racas.all()) {
        int n = 0;
        for (const auto& npc : db.all()) n += npc.raca == r.id ? 1 : 0;
        CHECK_MESSAGE(n >= 2, r.id);
    }
    std::set<std::string> distritos;
    for (const auto& npc : db.all()) {
        if (npc.mundo == "nexo") distritos.insert(npc.distrito);  // [eldoria] os da cidade
        // "limiar" = a câmara do chefe (#88): não é mundo, o jogo cria o NPC ao descer
        CHECK_MESSAGE((npc.mundo == "limiar" || data.mundos.find(npc.mundo) != nullptr), npc.id);
        CHECK_MESSAGE(data.racas.find(npc.raca) != nullptr, npc.id);
        if (!npc.faccao.empty()) CHECK_MESSAGE(data.faccoes.find(npc.faccao) != nullptr, npc.id);
        if (npc.comportamento == NpcBehavior::Patrulha) CHECK(npc.patrulha.size() >= 2);
    }
    CHECK(distritos == std::set<std::string>{"centro_neon", "zona_industrial", "bosque_sintetico"});
    const NpcDef* lethariel = db.find("lethariel");
    REQUIRE(lethariel);
    CHECK(lethariel->comportamento == NpcBehavior::Patrulha);
    CHECK(lethariel->patrulha.size() == 4);
}

TEST_CASE("npcs.json inválido é rejeitado com mensagem") {
    NpcDatabase db;
    std::string err;
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"npcs":[{"id":"a","nome":"A","raca":"orc",
        "comportamento":"dançando"}]})"), &err));
    CHECK(err.find("dançando") != std::string::npos);
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"npcs":[{"id":"a","nome":"A","raca":"orc",
        "comportamento":"patrulha","parametros":{"pontos":[[0,0,0]]}}]})"), &err));
}

TEST_CASE("Todos os diálogos de assets/data/dialogos carregam e todo NPC tem o seu") {
    DialogueRegistry reg;
    std::vector<std::string> erros;
    const bool ok = reg.loadDirectory(kAssets + "/data/dialogos", &erros);
    for (const auto& e : erros) MESSAGE(e);
    REQUIRE(ok);
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    for (const auto& npc : db.all()) {
        CHECK_MESSAGE(reg.find(npc.dialogo) != nullptr, npc.id);
        if (!npc.dialogoHostil.empty()) CHECK_MESSAGE(reg.find(npc.dialogoHostil), npc.id);
        const DialogueDef* d = reg.find(npc.dialogo);
        if (d) CHECK_MESSAGE(d->nos.size() >= 2, npc.id);
    }
}

TEST_CASE("Validação rejeita nó inexistente e mantém os válidos") {
    DialogueRegistry reg;
    std::vector<std::string> erros;
    const Json root = Json::parse(R"({"dialogos": [
        { "id": "bom", "inicio": "a", "nos": { "a": { "texto": "oi" } } },
        { "id": "ruim", "inicio": "a", "nos": { "a": { "texto": "oi",
            "opcoes": [{ "texto": "ir", "proximo": "nao_existe" }] } } },
        { "id": "sem_inicio", "inicio": "x", "nos": { "a": { "texto": "oi" } } },
        { "id": "entrada_ruim", "entradas": [{ "no": "zz" }], "nos": { "inicio": { "texto": "oi" } } },
        { "id": "cond_ruim", "nos": { "inicio": { "texto": "oi",
            "opcoes": [{ "texto": "x", "condicoes": [{ "signo": "leão" }] }] } } }
    ]})");
    CHECK_FALSE(reg.loadFromJson(root, &erros));
    CHECK(reg.find("bom") != nullptr);
    CHECK(reg.find("ruim") == nullptr);
    CHECK(reg.find("sem_inicio") == nullptr);
    CHECK(reg.find("entrada_ruim") == nullptr);
    CHECK(reg.find("cond_ruim") == nullptr);
    REQUIRE(erros.size() == 4);
    CHECK(erros[0].find("nao_existe") != std::string::npos);
}

TEST_CASE("Sessão: texto, opções filtradas, ações e fim") {
    Fixture f;
    DialogueRegistry reg;
    REQUIRE(reg.loadFromJson(exemplo()));
    const DialogueDef* d = reg.find("teste");
    REQUIRE(d);

    DialogueSession s;
    REQUIRE(s.start(*d, f.ctx));
    CHECK(s.node()->id == "a");
    CHECK(s.texto() == "Olá, Rook. Sou Kael.");
    CHECK(s.falante() == "Kael");
    REQUIRE(s.opcoes().size() == 2);  // "Segredo" exige a flag
    CHECK(s.opcoes()[0].texto == "Ajudar");

    CHECK(f.fac.relation("x", "z") == 0);
    REQUIRE(s.escolher(0));
    CHECK(f.fac.relation("x", "z") == 50);
    CHECK(f.flags.count("ajudou") == 1);
    CHECK(s.node()->id == "b");
    CHECK(s.falaDoJogador());
    CHECK(s.falante() == "Rook");
    // Nó sem opções oferece só "Encerrar".
    REQUIRE(s.opcoes().size() == 1);
    CHECK_FALSE(s.escolher(5));
    REQUIRE(s.escolher(0));
    CHECK_FALSE(s.active());
}

TEST_CASE("Condições: flag, raça do jogador e atitude escolhem a entrada") {
    Fixture f;
    DialogueRegistry reg;
    REQUIRE(reg.loadFromJson(exemplo()));
    const DialogueDef& d = *reg.find("teste");

    f.flags.insert("sabe");
    DialogueSession s;
    s.start(d, f.ctx);
    CHECK(s.opcoes().size() == 3);

    f.ctx.racaJogador = "anao";
    s.start(d, f.ctx);
    CHECK(s.node()->id == "orc");
    s.escolher(0);
    CHECK(s.node()->id == "a");

    f.ctx.faccaoJogador = "y";  // x e y estão em guerra
    CHECK(f.ctx.atitude() == Attitude::Hostil);
    s.start(d, f.ctx);
    CHECK(s.node()->id == "hostil");
    s.escolher(0);
    CHECK_FALSE(s.active());

    DialogueCondition c;
    c.tipo = DialogueCondition::Tipo::SemFlag;
    c.valores = {"sabe"};
    CHECK_FALSE(checkCondition(c, f.ctx));
    c.tipo = DialogueCondition::Tipo::RacaJogadorNao;
    c.valores = {"elfo"};
    CHECK(checkCondition(c, f.ctx));
    c.tipo = DialogueCondition::Tipo::FaccaoJogador;
    c.valores = {"y"};
    CHECK(checkCondition(c, f.ctx));
}

TEST_CASE("Ações: relação com outra facção e remover flag") {
    Fixture f;
    f.flags.insert("velha");
    DialogueAction a;
    a.tipo = DialogueAction::Tipo::AjustarRelacao;
    a.alvo = "y";
    a.valor = -20;
    applyAction(a, f.ctx);
    CHECK(f.fac.relation("y", "z") == -20);
    a.tipo = DialogueAction::Tipo::RemoverFlag;
    a.alvo = "velha";
    applyAction(a, f.ctx);
    CHECK(f.flags.empty());
}
