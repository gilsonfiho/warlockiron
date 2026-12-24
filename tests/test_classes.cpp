#include <doctest/doctest.h>

#include <algorithm>
#include <set>

#include "charclass/CharacterClass.hpp"
#include "combat/CombatSystem.hpp"
#include "item/Inventory.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
const GameData& dados() {
    static GameData d;
    static const bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

// Classes com números de teste, para não depender do ajuste do jogo.
GameData dadosComNumeros() {
    GameData d = dados();
    std::string err;
    const bool ok = d.classes.loadFromJson(Json::parse(R"({
        "regras": { "crescimento_a_cada_niveis": 3 },
        "padrao": { "humano": "bruto", "robo": "lata" },
        "classes": [
            { "id": "bruto", "racas": ["humano"], "atributos": { "forca": 3, "magia": -9 }, "vida": 25, "energia": -10,
              "velocidade": 0.9, "dano": 1.5, "resistencias": { "fisico": 0.2 }, "crescimento": ["vigor", "forca"] },
            { "id": "leve", "racas": ["humano"], "atributos": { "agilidade": 2 } },
            { "id": "lata", "racas": ["robo"] }
        ] })"), &err);
    REQUIRE_MESSAGE(ok, err);
    return d;
}

std::string erroDe(const char* json) {
    ClassRegistry c;
    std::string err;
    CHECK_FALSE(c.loadFromJson(Json::parse(json), &err));
    return err;
}
} // namespace

TEST_CASE("classes.json: cada raça tem a sua lista e uma classe padrão") {
    const GameData& d = dados();
    const std::set<std::string> humanoides = {"guerreiro", "mago", "arqueiro", "hacker"};
    const std::map<std::string, std::set<std::string>> esperado = {
        {"humano", humanoides}, {"elfo", humanoides}, {"anao", humanoides}, {"orc", humanoides},
        {"androide", {"soldado", "infiltrador"}},
        {"robo", {"blindado", "artilheiro"}},
        {"ia_holografica", {"generalista", "especialista"}},
    };
    REQUIRE(d.racas.all().size() == esperado.size());
    for (const RaceDef& r : d.racas.all()) {
        CAPTURE(r.id);
        std::set<std::string> ids;
        for (const ClassDef* c : d.classes.forRace(r.id)) {
            ids.insert(c->id);
            CHECK_FALSE(c->nome.empty());
            CHECK_FALSE(c->descricao.empty());
        }
        CHECK(ids == esperado.at(r.id));
        REQUIRE(d.classes.defaultFor(r.id));
        CHECK(ids.count(d.classes.defaultFor(r.id)->id) == 1);
    }
    CHECK(d.classes.findFor("robo", "mago") == nullptr);
    CHECK(d.classes.findFor("elfo", "mago") != nullptr);
}

TEST_CASE("Humanoides: cada classe se diferencia na ficha, no golpe e na resistência") {
    const GameData& d = dados();
    CombatSystem c;
    for (const char* raca : {"humano", "elfo", "anao", "orc"}) {
        CAPTURE(raca);
        World w(1);
        w.setData(&d);
        const EntityId alvo = w.spawnCharacter("N", "humano", EntityKind::Npc, {0, 0, 1});
        std::map<std::string, Entity> e;
        std::map<std::string, float> bate;
        for (const char* classe : {"guerreiro", "mago", "arqueiro", "hacker"}) {
            const EntityId id = w.spawnCharacter("J", raca, EntityKind::Player, {}, 0.0f, "", classe);
            e[classe] = *w.get(id);
            bate[classe] = c.computeDamage(w, *w.get(id), *w.get(alvo));
        }
        for (const char* outra : {"mago", "arqueiro", "hacker"}) {
            CAPTURE(outra);
            CHECK(e["guerreiro"].stats.vidaMax > e[outra].stats.vidaMax);
        }
        for (const char* outra : {"guerreiro", "arqueiro", "hacker"}) {
            CAPTURE(outra);
            CHECK(e["mago"].stats.energiaMax > e[outra].stats.energiaMax);
            CHECK(bate["arqueiro"] >= bate[outra]);
        }
        CHECK(e["arqueiro"].velocidade > e["hacker"].velocidade);
        CHECK(e["hacker"].velocidade > e["guerreiro"].velocidade);
        CHECK(bate["mago"] < bate["hacker"]);
        const auto resiste = [&](const char* classe, const char* tipo) { return d.classes.find(classe)->resistencia(tipo); };
        CHECK(resiste("guerreiro", "fisico") > 0.0f);
        CHECK(resiste("mago", "arcano") > 0.0f);
        CHECK(resiste("hacker", "energia") > 0.0f);
    }
}

TEST_CASE("Máquinas: as duas classes de cada raça se diferenciam e não tiram atributos") {
    const GameData& d = dados();
    CombatSystem c;
    World w(1);
    w.setData(&d);
    const EntityId alvo = w.spawnCharacter("N", "humano", EntityKind::Npc, {0, 0, 1});
    const auto joga = [&](const char* raca, const char* classe) {
        return w.spawnCharacter("J", raca, EntityKind::Player, {}, 0.0f, "", classe);
    };
    const auto ficha = [&](EntityId id) { return *w.get(id); };
    const auto bate = [&](EntityId id) { return c.computeDamage(w, *w.get(id), *w.get(alvo)); };

    const EntityId sol = joga("androide", "soldado"), inf = joga("androide", "infiltrador");
    CHECK(ficha(sol).stats.vidaMax > ficha(inf).stats.vidaMax);
    CHECK(ficha(inf).velocidade > ficha(sol).velocidade);
    CHECK(bate(inf) > bate(sol));

    const EntityId bli = joga("robo", "blindado"), art = joga("robo", "artilheiro");
    CHECK(ficha(bli).stats.vidaMax > ficha(art).stats.vidaMax);
    CHECK(ficha(art).stats.energiaMax > ficha(bli).stats.energiaMax);
    CHECK(bate(art) > bate(bli));

    const EntityId ger = joga("ia_holografica", "generalista"), esp = joga("ia_holografica", "especialista");
    CHECK(ficha(ger).stats.vidaMax > ficha(esp).stats.vidaMax);
    CHECK(ficha(esp).stats.energiaMax > ficha(ger).stats.energiaMax);
    CHECK(bate(esp) > bate(ger));

    // Requisitos de equipamento de um save antigo continuam atendidos depois de a classe ganhar números.
    for (const char* id : {"soldado", "infiltrador", "blindado", "artilheiro", "generalista", "especialista"}) {
        CAPTURE(id);
        const ClassDef* def = d.classes.find(id);
        REQUIRE(def);
        for (const std::string& n : attributeNames()) CHECK(attributeValue(def->atributos, n) >= 0);
        CHECK_FALSE(def->crescimento.empty());
    }
}

TEST_CASE("Classe inválida no JSON é recusada com o motivo") {
    CHECK(erroDe(R"({"classes":[{"id":"x","racas":["elfo"]},{"id":"x","racas":["elfo"]}]})").find("duplicada") != std::string::npos);
    CHECK(erroDe(R"({"classes":[{"id":"x","racas":["elfo"],"atributos":{"carisma":1}}]})").find("carisma") != std::string::npos);
    CHECK(erroDe(R"({"classes":[{"id":"x","racas":["elfo"],"crescimento":["sorte"]}]})").find("sorte") != std::string::npos);
    CHECK(erroDe(R"({"classes":[{"id":"x","racas":["elfo"],"resistencias":{"gelo":0.1}}]})").find("gelo") != std::string::npos);
    CHECK(erroDe(R"({"classes":[{"id":"x","racas":["elfo"],"dano":0}]})").find("dano") != std::string::npos);
    CHECK_FALSE(erroDe(R"({"classes":[{"id":"x"}]})").empty());

    // Referências às raças: inexistente, sem classe e padrão que a raça não pode usar.
    ClassRegistry c;
    REQUIRE(c.loadFromJson(Json::parse(R"({"padrao":{"elfo":"y"},"classes":[
        {"id":"x","racas":["elfo","dragao"]},{"id":"y","racas":["orc"]}]})")));
    std::vector<std::string> erros;
    CHECK_FALSE(c.validate(dados().racas, &erros));
    const auto tem = [&](const std::string& t) {
        return std::any_of(erros.begin(), erros.end(), [&](const std::string& e) { return e.find(t) != std::string::npos; });
    };
    CHECK(tem("raça inexistente: dragao"));
    CHECK(tem("raça sem nenhuma classe: robo"));
    CHECK(tem("classe padrão inválida para elfo"));
    CHECK(tem("raça sem classe padrão: orc"));
}

TEST_CASE("Classe soma na ficha: atributos, vida, energia, velocidade e crescimento") {
    const GameData d = dadosComNumeros();
    const RaceDef& h = *d.racas.find("humano");
    const Progress p1;
    const DerivedStats sem = computeStats(h, {}, p1, d.progressao);
    const DerivedStats com = computeStats(h, classTraits(d.classes, "humano", "bruto", 1), p1, d.progressao);
    CHECK(com.vidaMax == doctest::Approx(sem.vidaMax + 25.0f + 3 * 2.0f));      // +25 e 3 de força
    CHECK(com.energiaMax == doctest::Approx(sem.energiaMax - 10.0f - 3 * 2.0f)); // magia 3 - 9 para em 0
    CHECK(com.velocidade == doctest::Approx(sem.velocidade * 0.9f));
    CHECK(effectiveAttributes(h, classTraits(d.classes, "humano", "bruto", 1), p1).magia == 0);

    // Crescimento: níveis 3, 6 e 9 dão vigor, força e vigor.
    const auto cresce = [&](int n) { return classTraits(d.classes, "humano", "bruto", n).atributos; };
    CHECK(cresce(2).vigor == 0);
    CHECK(cresce(3).vigor == 1);
    CHECK(cresce(6).forca == 4);
    CHECK(cresce(9).vigor == 2);
    // Classe de outra raça não vale.
    CHECK(classTraits(d.classes, "robo", "bruto", 5).def == nullptr);
}

TEST_CASE("Classe muda o dano causado e o recebido") {
    const GameData d = dadosComNumeros();
    World w(1);
    w.setData(&d);
    CombatSystem c;
    const EntityId b = w.spawnCharacter("B", "humano", EntityKind::Player, {}, 0.0f, "", "bruto");
    const EntityId n = w.spawnCharacter("N", "humano", EntityKind::Npc, {0, 0, 1});
    CHECK(w.get(n)->classeId.empty());  // NPC não tem classe
    const float doBruto = c.computeDamage(w, *w.get(b), *w.get(n));
    const float noBruto = c.computeDamage(w, *w.get(n), *w.get(b));
    w.get(b)->classeId.clear();
    CHECK(doBruto == doctest::Approx(c.computeDamage(w, *w.get(b), *w.get(n)) * 1.5f * (1.0f + 3 * d.combate.regras.bonusForca)));
    CHECK(noBruto == doctest::Approx(c.computeDamage(w, *w.get(n), *w.get(b)) * 0.8f));
}

TEST_CASE("Jogador nasce com a classe pedida ou com a padrão da raça") {
    const GameData& d = dados();
    World w(1);
    w.setData(&d);
    const auto cria = [&](const char* raca, const char* classe) {
        return *w.get(w.spawnCharacter("J", raca, EntityKind::Player, {}, 0.0f, "", classe));
    };
    CHECK(cria("elfo", "mago").classeId == "mago");
    CHECK(cria("elfo", "mago").classeEscolhida);
    for (const char* invalida : {"", "blindado", "nao_existe"}) {
        const Entity e = cria("elfo", invalida);
        CHECK(e.classeId == d.classes.defaultFor("elfo")->id);
        CHECK_FALSE(e.classeEscolhida);
    }
}

TEST_CASE("Save guarda raça e classe em todas as combinações") {
    const GameData& d = dados();
    for (const RaceDef& r : d.racas.all()) {
        for (const ClassDef* c : d.classes.forRace(r.id)) {
            CAPTURE(r.id);
            CAPTURE(c->id);
            World w(7);
            w.setData(&d);
            w.spawnCharacter("J", r.id, EntityKind::Player, {}, 0.0f, "", c->id);
            SaveData s = saveFromJson(saveToJson(captureSave(w, nullptr)));
            CHECK_FALSE(normalizeSave(s, d));
            World w2(7);
            w2.setData(&d);
            applySave(w2, s, nullptr);
            CHECK(w2.player()->racaId == r.id);
            CHECK(w2.player()->classeId == c->id);
            CHECK(w2.player()->classeEscolhida);
        }
    }
}

TEST_CASE("Save da versão 6 ganha a classe padrão sem perder progresso") {
    const GameData& d = dados();
    for (const RaceDef& r : d.racas.all()) {
        CAPTURE(r.id);
        World w(4242);
        w.setData(&d);
        Entity* p = w.get(w.spawnCharacter("Vex", r.id, EntityKind::Player, {30, 0, -18}, 0.7f));
        addXp(p->progresso, d.progressao.xpTotalAte(12) + 70, d.progressao, r.id);
        spendAttributePoint(p->progresso, "vigor");
        applyProgressionStats(*p, r, classTraits(d.classes, *p), d.progressao, true);
        Inventory inv(&d.itens);
        inv.giveStarterKit(r.id);
        SaveData s = captureSave(w, nullptr);
        s.inventario = inv.toJson();
        s.descobertas = {"centro_neon"};
        s.extra["flags"] = Json::array({"a"});
        s.extra["campanha"] = Json{{"ato", "ato2"}};
        Json v6 = saveToJson(s);
        v6["versao"] = 6;
        v6["jogador"].erase("classe");
        v6["jogador"].erase("classe_escolhida");

        SaveData lido = saveFromJson(v6);
        CHECK(lido.versao == 6);
        CHECK(lido.classeId.empty());
        CHECK(normalizeSave(lido, d));
        CHECK(lido.classeId == d.classes.defaultFor(r.id)->id);
        CHECK_FALSE(lido.classeEscolhida);
        CHECK_FALSE(normalizeSave(lido, d));

        // Tudo o mais volta idêntico ao gravar de novo.
        Json v7 = saveToJson(lido);
        CHECK(v7["versao"] == kSaveVersao);
        v7["versao"] = 6;
        v7["jogador"].erase("classe");
        v7["jogador"].erase("classe_escolhida");
        CHECK(v7 == v6);

        World w2(4242);
        w2.setData(&d);
        applySave(w2, lido, nullptr);
        const Entity& q = *w2.player();
        CHECK(q.progresso.nivel == 12);
        CHECK(q.progresso.gastos.vigor == 1);
        CHECK(q.stats.vidaMax == doctest::Approx(p->stats.vidaMax));
        // Continua "sem escolha" depois de jogar e salvar, para a tela de classe poder oferecer.
        CHECK_FALSE(q.classeEscolhida);
        CHECK_FALSE(captureSave(w2, nullptr).classeEscolhida);
    }
}

TEST_CASE("Save com classe inexistente ou de outra raça volta para a padrão") {
    const GameData& d = dados();
    SaveData s = saveFromJson(Json::parse(R"({"versao":7,"jogador":{"nome":"Zé","raca":"robo","classe":"mago","classe_escolhida":true}})"));
    CHECK(normalizeSave(s, d));
    CHECK(s.racaId == "robo");
    CHECK(s.classeId == "blindado");
    CHECK_FALSE(s.classeEscolhida);
}

TEST_CASE("Save sem classe escolhida oferece a escolha uma vez") {
    SaveData s;
    s.racaId = "elfo";
    normalizeSave(s, dados());
    REQUIRE(precisaEscolherClasse(s, dados()));

    CHECK_FALSE(escolherClasse(s, dados(), "blindado"));  // classe de outra raça
    CHECK(s.classeId == "arqueiro");
    CHECK_FALSE(s.classeEscolhida);

    REQUIRE(escolherClasse(s, dados(), "mago"));
    const SaveData lido = saveFromJson(saveToJson(s));
    CHECK(lido.classeId == "mago");
    CHECK_FALSE(precisaEscolherClasse(lido, dados()));
}
