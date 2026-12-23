// [#95] Saque dos mobs: contexto, raridade com peso, nível, pity, chefes, fendas e materiais.
#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <set>

#include "glossary/Glossary.hpp"
#include "item/GroundLoot.hpp"
#include "mob/Drops.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

// Banco pequeno sobre os itens reais: um grupo de equipamento com uma linha por raridade.
DropDatabase mini(float chance, const char* pity = "[]") {
    DropDatabase db;
    const std::string j = std::string(R"({
      "regras": { "raridade": { "pesos": {"comum":60,"incomum":28,"raro":9,"epico":2.5,"lendario":0.5},
                                "por_nivel": {"comum":0,"incomum":0,"raro":0,"epico":0,"lendario":0} },
                  "pity": )") + pity + R"( },
      "tabelas": [ { "id": "t", "grupos": [
        {"id":"equipamento","chance":)" + std::to_string(chance) + R"(,"por_raridade":true,"linhas":[
          {"item":"espada_neon"},{"item":"pistola_neon"},{"item":"katana_monofilamento"},{"item":"sobretudo_runico"}]} ] } ] })";
    std::string err;
    REQUIRE_MESSAGE(db.loadFromJson(Json::parse(j), &err), err);
    REQUIRE_MESSAGE(db.bind(data().itens, &err), err);
    return db;
}

Rarity raridadeDe(const std::string& item) { return data().itens.find(item)->raridade; }

int equipamentos(const std::vector<DropRoll>& v) {
    int n = 0;
    for (const DropRoll& r : v) n += data().itens.find(r.item)->equipavel() ? r.quantidade : 0;
    return n;
}

std::set<std::string> todosItens(const std::string& tabela, const DropContext& ctx, int rolls) {
    std::set<std::string> s;
    Random rng(99);
    for (int i = 0; i < rolls; ++i) {
        for (const DropRoll& r : data().drops.roll(tabela, ctx, rng)) s.insert(r.item);
    }
    return s;
}
} // namespace

TEST_CASE("raridade: 200 abates seguem os pesos configurados (tolerância de 15 pontos) e 20000 (3 pontos)") {
    const DropDatabase db = mini(1.0f);
    // nível 1, sem deslocamento: comum 60, incomum 28, raro 9, épico 2.5 (soma 99,5 sem lendário na tabela)
    const float total = 60 + 28 + 9 + 2.5f;
    const float esperado[4] = {60 / total, 28 / total, 9 / total, 2.5f / total};
    for (const int n : {200, 20000}) {
        Random rng(1234);
        int cont[5] = {0, 0, 0, 0, 0};
        for (int i = 0; i < n; ++i) {
            const auto v = db.roll("t", DropContext{}, rng);
            REQUIRE(v.size() == 1);
            ++cont[static_cast<int>(raridadeDe(v[0].item))];
        }
        const float tol = n == 200 ? 0.15f : 0.03f;
        for (int r = 0; r < 4; ++r) {
            INFO("n=" << n << " raridade " << r);
            CHECK(std::fabs(static_cast<float>(cont[r]) / static_cast<float>(n) - esperado[r]) < tol);
        }
    }
}

TEST_CASE("raridade: o nível do mob desloca os pesos para cima") {
    const auto& db = data().drops;
    const auto w1 = db.pesosRaridade(1);
    const auto w14 = db.pesosRaridade(14);
    CHECK(w14[2] > w1[2]);
    CHECK(w14[4] > w1[4]);
    CHECK(w14[0] < w1[0]);
    CHECK(db.pesosRaridade(14, 2.0f)[2] == doctest::Approx(w14[2] * 2.0f));
}

TEST_CASE("contexto: o mesmo mob rende saque diferente no Nexo e em Eldoria") {
    DropContext nexo{"nexo", "arcano", "floresta_ancestral", 3, -1.0f};
    DropContext eldoria = nexo;
    eldoria.mundo = "eldoria";
    const auto a = todosItens("lobo_espectral", nexo, 600);
    const auto b = todosItens("lobo_espectral", eldoria, 600);
    CHECK(a != b);
    CHECK(a.count("estilhaco_de_portal") == 1);  // criatura arcana longe de casa
    CHECK(b.count("estilhaco_de_portal") == 0);
    CHECK(b.count("po_de_luar") == 1);
    // origem tecnológica em Eldoria deixa resíduo de Vértice; no Nexo, não
    DropContext tn{"nexo", "tecnologico", "centro_neon", 3, -1.0f};
    DropContext te = tn;
    te.mundo = "eldoria";
    CHECK(todosItens("drone_vigia", te, 600).count("residuo_de_vertice") == 1);
    CHECK(todosItens("drone_vigia", tn, 600).count("residuo_de_vertice") == 0);
}

TEST_CASE("contexto: variações nomeadas têm tabela própria") {
    for (const char* id : {"goblin_incendiario", "cavaleiro_de_ossos", "lobo_alfa_espectral", "drone_cacador", "cao_de_caca",
                           "mecha_corrompido", "golem_sucata_runica", "elemental_neon", "cavaleiro_cromado"}) {
        INFO(id);
        const MobDef* m = data().mobs.find(id);
        REQUIRE(m);
        CHECK(m->drops == id);
        const DropTable* t = data().drops.find(id);
        REQUIRE(t);
        CHECK(!t->herda.empty());
    }
}

TEST_CASE("nível: nível baixo e alto rendem saque diferente (quantidade e itens raros)") {
    DropContext baixo{"eldoria", "arcano", "ruinas_elficas", 1, -1.0f};
    DropContext alto = baixo;
    alto.nivel = 14;
    long qBaixo = 0, qAlto = 0;
    Random r1(5), r2(5);
    for (int i = 0; i < 3000; ++i) {
        for (const DropRoll& r : data().drops.roll("esqueleto_runico", baixo, r1)) qBaixo += r.quantidade;
        for (const DropRoll& r : data().drops.roll("esqueleto_runico", alto, r2)) qAlto += r.quantidade;
    }
    CHECK(qAlto > qBaixo * 1.3);
    // nivel_min esconde raro em mob fraco
    CHECK(todosItens("esqueleto_runico", baixo, 4000).count("sabre_runico") == 0);
    CHECK(todosItens("esqueleto_runico", alto, 4000).count("sabre_runico") == 1);
}

TEST_CASE("pity: dispara no abate definido, zera ao cair o raro e persiste no save") {
    const DropDatabase db = mini(0.0f, R"([{"raridade":"raro","inicio":3,"garantia":5}])");
    DropPity pity;
    Random rng(7);
    int primeiro = 0;
    for (int k = 1; k <= 12 && !primeiro; ++k) {
        const auto v = db.roll("t", DropContext{}, rng, &pity);
        if (!v.empty()) {
            CHECK(raridadeDe(v[0].item) >= Rarity::Raro);
            primeiro = k;
        }
    }
    CHECK(primeiro >= 5);  // até o 'inicio' a chance não sobe
    CHECK(primeiro <= 6);  // no abate seguinte à 'garantia' o raro é certo
    CHECK(pity.get(Rarity::Raro) == 0);

    // persiste: salvar e carregar
    db.roll("t", DropContext{}, rng, &pity);
    db.roll("t", DropContext{}, rng, &pity);
    const int c = pity.get(Rarity::Raro);
    CHECK(c >= 1);
    DropPity carregado;
    carregado.fromJson(Json::parse(pity.toJson().dump()));
    CHECK(carregado.get(Rarity::Raro) == c);
    // save antigo sem o bloco começa em zero
    DropPity antigo;
    antigo.fromJson(Json());
    CHECK(antigo.get(Rarity::Raro) == 0);
    antigo.fromJson(Json::object());
    CHECK(antigo.get(Rarity::Epico) == 0);
}

TEST_CASE("pity: o abate sem jogador (sem contador) não muda nada e o json inválido é recusado") {
    const DropDatabase db = mini(0.0f, R"([{"raridade":"raro","inicio":1,"garantia":2}])");
    Random rng(3);
    for (int i = 0; i < 20; ++i) CHECK(db.roll("t", DropContext{}, rng, nullptr).empty());
    DropDatabase ruim;
    CHECK_FALSE(ruim.loadFromJson(Json::parse(R"({"regras":{"pity":[{"raridade":"raro","inicio":5,"garantia":5}]},"tabelas":[]})")));
    CHECK_FALSE(ruim.loadFromJson(Json::parse(
        R"({"tabelas":[{"id":"x","grupos":[{"id":"g","linhas":[{"item":"a","peso":0}]}]}]})")));
}

TEST_CASE("equipamento: nenhum mob solta mais de um por abate, salvo chefe (até 2)") {
    const GameData& d = data();
    const char* mundos[] = {"nexo", "eldoria"};
    const char* origens[] = {"arcano", "tecnologico", "hibrido"};
    Random rng(2024);
    for (const MobDef& m : d.mobs.all()) {
        const DropTable* t = d.drops.find(m.drops);
        REQUIRE(t);
        const int limite = m.chefe ? 2 : 1;
        for (int i = 0; i < 400; ++i) {
            DropContext ctx{mundos[i % 2], origens[i % 3], m.distrito, m.nivel, -1.0f};
            DropPity pity;
            pity.set(Rarity::Raro, 40);  // com pity no limite também
            INFO(m.id);
            CHECK(equipamentos(d.drops.roll(m.drops, ctx, rng, &pity)) <= limite);
        }
    }
}

TEST_CASE("chefes: todo chefe tem tabela própria e garante um item do conjunto") {
    const GameData& d = data();
    int chefes = 0;
    for (const MobDef& m : d.mobs.all()) {
        const DropTable* t = d.drops.find(m.drops);
        REQUIRE(t);
        CHECK(t->chefe == m.chefe);
        if (!m.chefe) continue;
        ++chefes;
        INFO(m.id);
        int usos = 0;
        for (const MobDef& o : d.mobs.all()) usos += o.drops == m.drops ? 1 : 0;
        CHECK(usos == 1);  // exclusiva
        // conjunto garantido: a cada abate cai ao menos um equipamento do grupo "conjunto"
        const DropGroup* conjunto = nullptr;
        for (const DropGroup& g : t->grupos) {
            if (g.id == "conjunto") conjunto = &g;
        }
        REQUIRE(conjunto);
        CHECK(conjunto->garantido);
        std::set<std::string> set;
        for (const DropLine& l : conjunto->linhas) set.insert(l.item);
        Random rng(8);
        for (int i = 0; i < 100; ++i) {
            const auto v = d.drops.roll(m.drops, DropContext{"eldoria", "arcano", m.distrito, m.nivel, -1.0f}, rng);
            bool achou = false;
            for (const DropRoll& r : v) achou = achou || set.count(r.item) > 0;
            CHECK(achou);
        }
    }
    CHECK(chefes >= 7);
    for (const char* id : {"arauto_runico", "sentinela_da_fenda", "tecnomago_rompido", "guardiao_musgo", "filhote_dragao"}) {
        const MobDef* m = d.mobs.find(id);
        REQUIRE(m);
        CHECK(m->chefe);
    }
}

TEST_CASE("fendas: cada tipo tem item exclusivo e fechar rápido garante o bônus") {
    const GameData& d = data();
    std::map<MobOrigin, std::string> exclusivos;
    for (const RiftDef& f : d.eventos.all()) {
        const DropTable* t = d.drops.find(f.recompensa.drops);
        REQUIRE(t);
        // exclusivo = item do grupo "exclusivo" que nenhuma outra tabela solta
        const DropGroup* g = nullptr;
        for (const DropGroup& x : t->grupos) {
            if (x.id == "exclusivo") g = &x;
        }
        REQUIRE(g);
        const std::string item = g->linhas.front().item;
        for (const DropTable& o : d.drops.all()) {
            if (o.id == t->id) continue;
            const auto v = d.drops.possibleItems(o.id);
            CHECK(std::find(v.begin(), v.end(), item) == v.end());
        }
        exclusivos[f.origem] = item;

        DropContext rapido{f.mundo, mobOriginName(f.origem), "x", 8, 0.8f};
        DropContext lento = rapido;
        lento.tempoRestante = 0.1f;
        Random rng(31);
        int comRapido = 0, comLento = 0;
        for (int i = 0; i < 300; ++i) {
            for (const DropRoll& r : d.drops.roll(t->id, rapido, rng)) comRapido += r.item == item ? 1 : 0;
            for (const DropRoll& r : d.drops.roll(t->id, lento, rng)) comLento += r.item == item ? 1 : 0;
        }
        INFO(f.id);
        CHECK(comRapido == 300);         // bônus de conclusão rápida: exclusivo garantido
        CHECK(comLento < 300);           // no limite do tempo é só sorte
        CHECK(comLento > 0);
    }
    CHECK(exclusivos.size() == 3);
}

TEST_CASE("materiais temáticos: existem, têm lore, são obtíveis e aparecem no glossário") {
    GameData& d = data();
    Json root;
    REQUIRE(loadJsonFile(d.dataPath("itens_saque.json"), root));
    Glossary g;
    int materiais = 0;
    for (const Json& j : root.at("itens")) {
        const std::string id = j.at("id").get<std::string>();
        const ItemDef* it = d.itens.find(id);
        REQUIRE(it);
        CHECK(it->descricao.size() > 60);
        if (it->tipo == ItemType::Material) ++materiais;
        bool obtivel = false;
        for (const DropTable& t : d.drops.all()) {
            const auto v = d.drops.possibleItems(t.id);
            obtivel = obtivel || std::find(v.begin(), v.end(), id) != v.end();
        }
        INFO(id);
        CHECK(obtivel);
        g.discoverItem(id);
    }
    CHECK(materiais >= 10);
    const auto entradas = g.entries(d, GlossaryCategory::Itens);
    for (const Json& j : root.at("itens")) {
        const std::string id = j.at("id").get<std::string>();
        const auto it = std::find_if(entradas.begin(), entradas.end(), [&](const GlossaryEntry& e) { return e.id == id; });
        REQUIRE(it != entradas.end());
        CHECK(it->revelado);
    }
}

TEST_CASE("drops.json: todo item existe, tabelas de mobs e fendas resolvem e o feedback cobre as 5 raridades") {
    const GameData& d = data();
    for (const DropTable& t : d.drops.all()) {
        for (const std::string& item : d.drops.possibleItems(t.id)) {
            INFO(t.id << " " << item);
            CHECK(d.itens.find(item) != nullptr);
        }
    }
    for (const MobDef& m : d.mobs.all()) CHECK(d.drops.find(m.drops) != nullptr);
    const DropRules& r = d.drops.regras();
    std::set<std::string> sons;
    for (const DropFeedback& f : r.feedback) sons.insert(f.som);
    CHECK(sons.size() >= 4);  // comum/incomum dividem; raro, épico e lendário têm som próprio
    CHECK(r.feedback[4].coluna > r.feedback[2].coluna);
    CHECK(r.feedback[4].duracaoMult > r.feedback[0].duracaoMult);
    CHECK(r.prioridadeDono > 0.0f);
    // o saque rejeita item inexistente ao carregar
    DropDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({"tabelas":[{"id":"x","grupos":[{"id":"g","linhas":[{"item":"nao_existe"}]}]}]})")));
    CHECK_FALSE(db.bind(d.itens));
    // só chefe pode soltar mais de um equipamento
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"tabelas":[{"id":"y","max_equipamento":2,"grupos":[]}]})")));
}

TEST_CASE("chão: dono tem prioridade, raro dura mais e 'pegar tudo' junta o que está ao alcance") {
    GroundLoot chao;
    chao.reseed(1);
    const Vec3 corpo{0, 0, 0};
    const uint32_t a = chao.drop("espada_neon", 1, corpo, 0.5f, 1.0f, 7, 10.0f);
    const uint32_t b = chao.drop("katana_monofilamento", 1, corpo, 0.5f, 3.0f, 7, 10.0f);
    CHECK(chao.nearest(corpo, 2.0f, 7) != nullptr);
    CHECK(chao.nearest(corpo, 2.0f, 9) == nullptr);  // outro jogador, dentro da prioridade
    CHECK(chao.allNear(corpo, 2.0f, 7).size() == 2);
    CHECK(chao.allNear(corpo, 2.0f, 9).empty());
    chao.update(11.0f, 100.0f);
    CHECK(chao.nearest(corpo, 2.0f, 9) != nullptr);  // passou a prioridade
    chao.update(100.0f, 100.0f);                     // 111 s: o comum (100 s) some, o raro (300 s) fica
    CHECK(chao.find(a) == nullptr);
    CHECK(chao.find(b) != nullptr);
}
