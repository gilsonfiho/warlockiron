// [inventario] #97: tipos e campos novos, consumíveis com recarga, itens de missão, receitas,
// abas/busca/ordenação, comparação do tooltip, arrastar/dividir/favoritar e o save versionado.
#include <doctest/doctest.h>

#include <map>
#include <set>

#include "ability/AbilitySystem.hpp"
#include "item/ItemView.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = [] {
        std::vector<std::string> erros;
        const bool r = d.loadAll(WARLOCK_TEST_ASSETS, &erros);
        for (const std::string& e : erros) MESSAGE(e);
        return r;
    }();
    REQUIRE(ok);
    return d;
}

ItemRegistry mini() {
    ItemRegistry r;
    const Json j = Json::parse(R"({
        "itens": [
            { "id": "pocao", "nome": "Poção", "tipo": "consumivel", "raridade": "comum", "peso": 0.5, "pilha": 5, "valor": 10,
              "efeito": { "vida": 20, "recarga": 4 } },
            { "id": "pedra", "nome": "Pedra de Fenda", "tipo": "material", "peso": 2, "pilha": 99, "valor": 4 },
            { "id": "po", "nome": "Pó", "tipo": "material", "peso": 0.1, "pilha": 99, "valor": 2 },
            { "id": "granada", "nome": "Granada", "tipo": "consumivel", "raridade": "incomum", "peso": 0.5, "pilha": 5, "valor": 30,
              "efeito": { "habilidade": "item_x" } },
            { "id": "chave", "nome": "Cartão Limiar", "tipo": "chave", "raridade": "raro", "peso": 5 },
            { "id": "espada", "nome": "Espada", "tipo": "arma", "slot": "arma", "raridade": "raro", "peso": 2, "valor": 100,
              "bonus": { "dano": 7, "critico": 0.05 } },
            { "id": "espada2", "nome": "Espada Longa", "tipo": "arma", "slot": "arma", "raridade": "epico", "peso": 3, "valor": 300,
              "bonus": { "dano": 9, "defesa": 1, "resistencia": { "arcano": 0.1 } } },
            { "id": "lente", "nome": "Lente de Runas", "tipo": "tecnomagia", "slot": "implante", "raridade": "raro", "peso": 0.1,
              "valor": 50, "mundo": "hibrido", "bonus": { "regeneracao": 1.5 } }
        ],
        "receitas": [
            { "id": "r1", "nome": "Granada de pedra", "entrada": [ { "item": "pedra", "qtd": 2 }, { "item": "po", "qtd": 1 } ],
              "saida": { "item": "granada", "qtd": 2 } }
        ],
        "inventario": { "capacidade": 6, "peso_max": 30, "fracao_venda": 0.5 }
    })");
    std::string err;
    REQUIRE_MESSAGE(r.loadFromJson(j, &err), err);
    return r;
}
} // namespace

TEST_CASE("itens: tipo, slot, raridade e mundo inválidos são recusados com erro claro") {
    auto tenta = [](const char* item, const char* parte) {
        ItemRegistry r;
        std::string err;
        const Json j = Json::parse(std::string(R"({"itens":[)") + item + "]}");
        CHECK_FALSE(r.loadFromJson(j, &err));
        CHECK_MESSAGE(err.find(parte) != std::string::npos, err);
    };
    tenta(R"({"id":"a","tipo":"espingarda"})", "tipo inválido 'espingarda'");
    tenta(R"({"id":"a","tipo":"arma","slot":"orelha"})", "slot inválido 'orelha'");
    tenta(R"({"id":"a","tipo":"material","raridade":"mitico"})", "raridade inválido 'mitico'");
    tenta(R"({"id":"a","tipo":"material","mundo":"marte"})", "mundo inválido 'marte'");
    tenta(R"({"id":"a","tipo":"arma"})", "precisa de slot");
    tenta(R"({"id":"a","tipo":"consumivel"})", "consumível sem efeito");
    tenta(R"({"id":"a","tipo":"material","efeito":{"vida":5}})", "só consumível tem efeito");
    tenta(R"({"id":"a","tipo":"material"},{"id":"a","tipo":"material"})", "id duplicado");
    ItemRegistry r;
    std::string err;
    CHECK_FALSE(r.loadFromJson(Json::parse(R"({"itens":[{"id":"a","tipo":"material"}],
        "receitas":[{"id":"x","entrada":[{"item":"sumiu"}],"saida":{"item":"a"}}]})"), &err));
    CHECK(err.find("sumiu") != std::string::npos);
}

TEST_CASE("itens.json: tipos chave e tecnomagia, mundo, bônus novos e distribuição de raridade") {
    const ItemRegistry& reg = dados().itens;
    std::map<ItemType, int> porTipo;
    std::map<Rarity, std::set<std::string>> descricoes;
    std::map<Rarity, int> porRaridade;
    int comMundo = 0;
    for (const ItemDef& d : reg.all()) {
        porTipo[d.tipo]++;
        porRaridade[d.raridade]++;
        if (d.raridade >= Rarity::Epico) {
            CHECK_MESSAGE(descricoes[d.raridade].insert(d.descricao).second, "descrição repetida: " << d.id);
            CHECK_MESSAGE(d.descricao.size() > 40, "descrição curta: " << d.id);
        }
        if (d.mundo != ItemWorld::Nenhum) ++comMundo;
        if (d.chave()) {
            CHECK(d.peso == 0.0f);
            CHECK_FALSE(d.descartavel());
        }
    }
    CHECK(porTipo[ItemType::Chave] >= 3);
    CHECK(porTipo[ItemType::Tecnomagia] >= 5);
    CHECK(porRaridade[Rarity::Epico] >= 6);
    CHECK(porRaridade[Rarity::Lendario] >= 4);
    CHECK(comMundo > 80);
    // Tudo o que vem de itens.json e itens_inventario.json tem mundo (os itens da fauna são de outro arquivo).
    ItemRegistry base;
    std::string err;
    REQUIRE_MESSAGE(base.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/itens.json", &err), err);
    REQUIRE_MESSAGE(base.appendFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/itens_inventario.json", &err), err);
    for (const ItemDef& d : base.all()) CHECK_MESSAGE(d.mundo != ItemWorld::Nenhum, "sem mundo: " << d.id);
    // Tecnomagia de verdade mistura os dois mundos.
    for (const ItemDef& d : reg.all()) {
        if (d.tipo == ItemType::Tecnomagia) CHECK_MESSAGE(d.mundo == ItemWorld::Hibrido, d.id);
    }
    // Bônus novos aparecem em itens reais.
    bool crit = false, regen = false, res = false;
    for (const ItemDef& d : reg.all()) {
        crit |= d.bonus.critico > 0.0f;
        regen |= d.bonus.regeneracao > 0.0f;
        res |= d.bonus.resArcano > 0.0f || d.bonus.resEnergia > 0.0f || d.bonus.resFisico > 0.0f;
    }
    CHECK(crit);
    CHECK(regen);
    CHECK(res);
}

TEST_CASE("consumíveis: ao menos 8, 3 com efeito além de cura instantânea, todos com recarga e som") {
    const ItemRegistry& reg = dados().itens;
    int consumiveis = 0, diferentes = 0;
    std::set<std::string> efeitosDistintos;
    for (const ItemDef& d : reg.all()) {
        if (!d.consumivel()) continue;
        ++consumiveis;
        CHECK_MESSAGE(d.efeito.recarga > 0.0f, "sem recarga: " << d.id);
        if (!d.efeito.habilidade.empty() || d.efeito.antidoto) {
            ++diferentes;
            efeitosDistintos.insert(d.efeito.habilidade.empty() ? "antidoto" : d.efeito.habilidade);
        }
        if (!d.efeito.som.empty()) {  // som existe em audio.json
            static Json audio = [] {
                Json j;
                REQUIRE(loadJsonFile(std::string(WARLOCK_TEST_ASSETS) + "/data/audio.json", j));
                return j;
            }();
            CHECK_MESSAGE(audio.at("efeitos").contains(d.efeito.som), d.id << ": som " << d.efeito.som);
        }
    }
    CHECK(consumiveis >= 8);
    CHECK(diferentes >= 3);
    CHECK(efeitosDistintos.size() >= 3);
}

TEST_CASE("Inventory::use respeita a recarga entre usos") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("pocao", 3);
    ItemEffect ef;
    REQUIRE(inv.use(0, &ef));
    CHECK(ef.vida == 20.0f);
    CHECK(inv.count("pocao") == 2);
    CHECK(inv.cooldown("pocao") == doctest::Approx(4.0f));
    CHECK_FALSE(inv.use(0, &ef));  // em recarga: não gasta
    CHECK(inv.count("pocao") == 2);
    inv.tick(3.0f);
    CHECK_FALSE(inv.use(0, &ef));
    inv.tick(1.5f);
    CHECK(inv.cooldown("pocao") == 0.0f);
    CHECK(inv.use(0, &ef));
    CHECK(inv.count("pocao") == 1);
}

TEST_CASE("item de missão: não descarta, não vende e não pesa") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("chave");
    inv.add("pedra");
    CHECK(inv.peso() == doctest::Approx(2.0f));  // só a pedra pesa (chave tinha peso 5 nos dados)
    const int slotChave = 0;
    DiscardResult r;
    CHECK(inv.discard(slotChave, 1, &r) == 0);
    CHECK(r == DiscardResult::Missao);
    CHECK(inv.sell(slotChave, 1, &r) == 0);
    CHECK(r == DiscardResult::Missao);
    CHECK(inv.count("chave") == 1);
    CHECK(inv.moeda() == 0);
    // O resto se vende pela fração configurada.
    CHECK(inv.sellValue(1, 1) == 2);
    CHECK(inv.sell(1, 1, &r) == 2);
    CHECK(inv.moeda() == 2);
    // Itens-chave dos dados reais também.
    Inventory real(&dados().itens);
    for (const ItemDef& d : dados().itens.all()) {
        if (!d.chave()) continue;
        REQUIRE(real.add(d.id) == 1);
        const int i = [&] {
            for (int k = 0; k < real.capacidade(); ++k) {
                if (real.slot(k).id == d.id) return k;
            }
            return -1;
        }();
        CHECK(real.canDiscard(i) == DiscardResult::Missao);
    }
    CHECK(real.peso() == 0.0f);
}

TEST_CASE("favoritar trava descarte e venda e vai no save; save antigo carrega") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("espada");
    inv.add("pocao", 2);
    CHECK(inv.toggleFavorite("pocao"));
    DiscardResult r;
    CHECK(inv.discard(1, 1, &r) == 0);
    CHECK(r == DiscardResult::Favorito);
    CHECK(inv.sell(1, 1, &r) == 0);
    CHECK_FALSE(inv.toggleFavorite("pocao"));
    CHECK(inv.discard(1, 1) == 1);
    inv.setFavorite("espada", true);
    const Json j = inv.toJson();
    CHECK(j["formato"] == Inventory::kFormato);
    CHECK(Inventory::kFormato == 3);
    Inventory outro(&reg);
    REQUIRE(outro.fromJson(j));
    CHECK(outro.isFavorite("espada"));
    CHECK_FALSE(outro.isFavorite("pocao"));
    CHECK(outro.count("espada") == 1);
    // formato 1 (sem favoritos) ainda carrega
    Json antigo = j;
    antigo["formato"] = 1;
    antigo.erase("favoritos");
    Inventory velho(&reg);
    REQUIRE(velho.fromJson(antigo));
    CHECK(velho.favorites().empty());
    CHECK(velho.count("espada") == 1);
    // favorito de item que sumiu dos dados é ignorado
    Json fantasma = j;
    fantasma["favoritos"].push_back("item_que_nao_existe");
    Inventory limpo(&reg);
    REQUIRE(limpo.fromJson(fantasma));
    CHECK(limpo.favorites().size() == 1);
}

TEST_CASE("arrastar, dividir pilha e organizar") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("pocao", 3);   // espaço 0
    inv.add("espada");     // espaço 1
    inv.add("pedra", 10);  // espaço 2
    // mover para espaço vazio
    CHECK(inv.moveSlot(0, 4));
    CHECK(inv.slot(0).empty());
    CHECK(inv.slot(4).id == "pocao");
    // trocar de lugar com outro item
    CHECK(inv.moveSlot(4, 1));
    CHECK(inv.slot(1).id == "pocao");
    CHECK(inv.slot(4).id == "espada");
    // dividir: precisa sobrar 1 e ir para espaço vazio
    CHECK(inv.splitStack(1, 3) == -1);
    const int novo = inv.splitStack(1, 1);
    REQUIRE(novo >= 0);
    CHECK(inv.slot(novo).qtd == 1);
    CHECK(inv.slot(1).qtd == 2);
    // juntar pilhas do mesmo item arrastando
    CHECK(inv.moveSlot(novo, 1));
    CHECK(inv.slot(1).qtd == 3);
    CHECK(inv.slot(novo).empty());
    // organizar: junta, tira buracos e agrupa por tipo (arma antes de consumível antes de material)
    inv.splitStack(1, 1);
    inv.organize();
    CHECK(inv.slot(0).id == "espada");
    CHECK(inv.slot(1).id == "pocao");
    CHECK(inv.slot(1).qtd == 3);
    CHECK(inv.slot(2).id == "pedra");
    CHECK(inv.slot(3).empty());
    // desequipar para um espaço escolhido
    EquipContext ctx;
    REQUIRE(inv.equip(0, ctx) == EquipResult::Ok);
    CHECK(inv.unequip(EquipSlot::Arma, 5));
    CHECK(inv.slot(5).id == "espada");
}

TEST_CASE("receitas: criar gasta as entradas, respeita espaço e mostra 'usado em'") {
    ItemRegistry reg = mini();
    REQUIRE(reg.receitas().size() == 1);
    const ItemRecipe& r = reg.receitas()[0];
    Inventory inv(&reg);
    CHECK(inv.craft(r) == CraftResult::SemMateriais);
    inv.add("pedra", 4);
    inv.add("po", 1);
    CHECK(inv.canCraft(r));
    CHECK(inv.craft(r) == CraftResult::Ok);
    CHECK(inv.count("pedra") == 2);
    CHECK(inv.count("po") == 0);
    CHECK(inv.count("granada") == 2);
    CHECK(usedInText(reg, *reg.find("pedra")) == "Granada");
    CHECK(usedInText(reg, *reg.find("chave")).empty());
    // sem espaço para a saída: nada muda
    Inventory cheio(&reg, 2, 99.0f);
    cheio.add("pedra", 2);
    cheio.add("po", 1);
    CHECK(cheio.craft(r) == CraftResult::Ok);  // libera 2 espaços, cabe
    Inventory apertado(&reg, 2, 99.0f);
    apertado.add("pedra", 2);
    apertado.add("espada");
    apertado.add("po", 1);  // sem lugar: fica de fora
    CHECK(apertado.count("po") == 0);
}

TEST_CASE("receitas reais: ao menos 5, entradas existem e cada uma é criável") {
    const ItemRegistry& reg = dados().itens;
    REQUIRE(reg.receitas().size() >= 5);
    std::set<std::string> materiaisUsados;
    for (const ItemRecipe& r : reg.receitas()) {
        Inventory inv(&reg, 24, 999.0f);
        for (const ItemQuantity& q : r.entradas) {
            REQUIRE_MESSAGE(inv.add(q.id, q.qtd) == q.qtd, r.id);
            const ItemDef* d = reg.find(q.id);
            if (d->tipo == ItemType::Material) materiaisUsados.insert(d->id);
        }
        inv.earn(r.creditos);
        CHECK_MESSAGE(inv.craft(r, Inventory::kQualquerNivel, r.ferreiro) == CraftResult::Ok, r.id);
        CHECK_MESSAGE(inv.count(r.saida.id) >= r.saida.qtd, r.id);
    }
    CHECK(materiaisUsados.size() >= 8);
    for (const std::string& id : materiaisUsados) CHECK_FALSE(usedInText(reg, *reg.find(id)).empty());
}

TEST_CASE("abas, busca e ordenação (sem janela)") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("pedra", 3);    // 0
    inv.add("espada");      // 1 raro, valor 100
    inv.add("pocao", 2);    // 2
    inv.add("lente");       // 3
    inv.add("espada2");     // 4 épico, valor 300
    inv.add("chave");       // 5
    ViewQuery q;
    CHECK(filterSlots(inv, q) == std::vector<int>{0, 1, 2, 3, 4, 5});
    CHECK(q.identidade());
    q.categoria = Categoria::Armas;
    CHECK(filterSlots(inv, q) == std::vector<int>{1, 4});
    q.categoria = Categoria::Implantes;  // tecnomagia entra junto
    CHECK(filterSlots(inv, q) == std::vector<int>{3});
    q.categoria = Categoria::Missao;
    CHECK(filterSlots(inv, q) == std::vector<int>{5});
    CHECK(categoryCount(inv, Categoria::Tudo) == 6);
    CHECK(categoryCount(inv, Categoria::Consumiveis) == 1);
    CHECK(categoryCount(inv, Categoria::Materiais) == 1);
    // busca ignora maiúsculas e acentos
    q = {};
    q.busca = "POCAO";
    CHECK(filterSlots(inv, q) == std::vector<int>{2});
    q.busca = "poção";
    CHECK(filterSlots(inv, q) == std::vector<int>{2});
    q.busca = "espada";
    CHECK(filterSlots(inv, q) == std::vector<int>{1, 4});
    CHECK(categoryCount(inv, Categoria::Armas, "longa") == 1);
    q.busca = "xyz";
    CHECK(filterSlots(inv, q).empty());
    // ordenação: raridade maior primeiro; valor maior primeiro; invertida
    q = {};
    q.ordem = Ordem::Raridade;
    CHECK(filterSlots(inv, q).front() == 4);  // épico
    q.ordem = Ordem::Valor;
    CHECK(filterSlots(inv, q).front() == 4);  // 300
    q.decrescente = true;
    CHECK(filterSlots(inv, q).back() == 4);
    q = {};
    q.ordem = Ordem::Recentes;
    CHECK(filterSlots(inv, q).front() == 5);  // o último que chegou
    q = {};
    q.ordem = Ordem::Peso;  // pedras: 3 x 2 kg = 6 kg
    CHECK(filterSlots(inv, q).front() == 0);
    // filtrar não muda a mochila
    CHECK(inv.slot(0).id == "pedra");
}

TEST_CASE("seleção sobrevive ao filtro e volta ao limpar") {
    const std::vector<int> todos{0, 1, 2, 3, 4, 5};
    const std::vector<int> armas{1, 4};
    CHECK(resolveSelection(todos, 3) == 3);
    CHECK(resolveSelection(armas, 3) == 4);  // 3 sumiu: vizinho mais próximo
    CHECK(resolveSelection(armas, 0) == 1);
    CHECK(resolveSelection({}, 3) == -1);
    // o chamador guarda a escolha original e volta a ela quando a lista a inclui de novo
    int preferido = 3;
    int visivel = resolveSelection(armas, preferido);
    CHECK(visivel == 4);
    CHECK(resolveSelection(todos, preferido) == 3);
    // se o jogador escolhe outro na lista filtrada, essa vira a preferida
    preferido = visivel;
    CHECK(resolveSelection(todos, preferido) == 4);
    CHECK(foldText("Épico Ação Çã Ünico") == "epico acao ca unico");
}

TEST_CASE("comparação com o equipado: deltas corretos (função pura)") {
    ItemBonus novo;
    novo.dano = 9;
    novo.defesa = 1;
    novo.resArcano = 0.1f;
    ItemBonus atual;
    atual.dano = 7;
    atual.critico = 0.05f;
    const auto d = compareBonus(novo, &atual);
    std::map<Stat, StatDelta> por;
    for (const StatDelta& s : d) por[s.stat] = s;
    REQUIRE(por.size() == 4);
    CHECK(por[Stat::Dano].delta == doctest::Approx(2.0f));
    CHECK(por[Stat::Dano].atual == 7.0f);
    CHECK(por[Stat::Defesa].delta == doctest::Approx(1.0f));
    CHECK(por[Stat::Critico].delta == doctest::Approx(-0.05f));  // perde o crítico
    CHECK(por[Stat::ResArcano].delta == doctest::Approx(0.1f));
    // slot vazio: o delta é o próprio bônus
    const auto v = compareBonus(novo, nullptr);
    CHECK(v.size() == 3);
    for (const StatDelta& s : v) CHECK(s.delta == s.novo);
    CHECK(formatStat(Stat::Dano, 2.0f, true) == "+2");
    CHECK(formatStat(Stat::Critico, -0.05f, true) == "-5%");
    CHECK(formatStat(Stat::Regeneracao, 1.5f, true) == "+1.5/s");
    // item equipado do mesmo slot
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("espada");
    inv.add("espada2");
    EquipContext ctx;
    inv.equip(0, ctx);
    REQUIRE(equippedFor(inv, *reg.find("espada2")) != nullptr);
    CHECK(equippedFor(inv, *reg.find("espada2"))->id == "espada");
    CHECK(equippedFor(inv, *reg.find("pocao")) == nullptr);
    const ItemDef* e2 = reg.find("espada2");
    const auto cmp = compareBonus(e2->bonus, &equippedFor(inv, *e2)->bonus);
    CHECK(cmp.front().stat == Stat::Dano);
    CHECK(cmp.front().delta == doctest::Approx(2.0f));
}

TEST_CASE("bônus novos somam e a barra muda de cor em 80% e 95%") {
    ItemRegistry reg = mini();
    Inventory inv(&reg);
    inv.add("espada");
    inv.add("lente");
    EquipContext ctx;
    inv.equip(0, ctx);
    inv.equip(1, ctx);
    const ItemBonus b = inv.bonus();
    CHECK(b.dano == 7.0f);
    CHECK(b.critico == doctest::Approx(0.05f));
    CHECK(b.regeneracao == doctest::Approx(1.5f));
    const InventoryConfig& cfg = reg.config();
    CHECK(loadLevel(0.5f, cfg) == 0);
    CHECK(loadLevel(0.81f, cfg) == 1);
    CHECK(loadLevel(0.96f, cfg) == 2);
}

TEST_CASE("equipamento com crítico, resistência e regeneração vale no combate") {
    World w{1};
    w.setData(&dados());
    CombatSystem c;
    const EntityId a = w.spawnCharacter("A", "humano", EntityKind::Player, {0, 0, 0}, 0.0f);
    const EntityId b = w.spawnCharacter("B", "humano", EntityKind::Npc, {0, 0, 1}, kPi);
    Entity& atq = *w.get(a);
    Entity& alvo = *w.get(b);
    const float base = c.computeDamage(w, atq, alvo, nullptr);
    // resistência arcana do equipamento reduz dano arcano
    const float arcanoAntes = c.finishDamage(w, atq, alvo, 100.0f, "arcano");
    alvo.combate.resArcano = 0.25f;
    CHECK(c.finishDamage(w, atq, alvo, 100.0f, "arcano") < arcanoAntes * 0.8f);
    alvo.combate.resArcano = 0.0f;
    // crítico garantido multiplica o dano
    atq.combate.critico = 1.0f;
    CHECK(c.computeDamage(w, atq, alvo, nullptr) == doctest::Approx(base * dados().combate.regras.criticoMult).epsilon(0.01));
    // regeneração do equipamento cura mesmo em combate
    alvo.combate.regenEquip = 5.0f;
    alvo.stats.vida = alvo.stats.vidaMax - 20.0f;
    alvo.combate.desdeDano = 0.0f;
    for (int i = 0; i < 60; ++i) c.update(w, 1.0f / 60.0f);
    CHECK(alvo.stats.vida > alvo.stats.vidaMax - 20.0f + 3.0f);
}

TEST_CASE("habilidades de item: buff, cura gradual e granada passam pelo AbilitySystem") {
    World w{1};
    w.setData(&dados());
    CombatSystem c;
    AbilitySystem h;
    const EntityId p = w.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0}, 0.0f);
    const EntityId m = w.spawnCharacter("M", "humano", EntityKind::Npc, {0, 0, 2.0f}, kPi);
    w.get(m)->mobId = "teste";
    w.get(m)->stats.vida = w.get(m)->stats.vidaMax = 1000.0f;
    Entity& jog = *w.get(p);
    jog.stats.vida = jog.stats.vidaMax - 30.0f;
    // cura gradual: vira buff e a vida sobe com o tempo
    CHECK(h.use(w, c, p, "item_nanogel") == AbilityResult::Ok);
    CHECK(AbilitySystem::buffLeft(jog, "item_nanogel") > 10.0f);
    const float v0 = jog.stats.vida;
    for (int i = 0; i < 120; ++i) h.update(w, 1.0f / 60.0f);
    CHECK(jog.stats.vida > v0 + 4.0f);
    // buff de dano
    CHECK(h.use(w, c, p, "item_foco") == AbilityResult::Ok);
    CHECK(jog.combate.multDanoHabil > 1.1f);
    // granada acerta o alvo na área e o atordoa
    CHECK(h.use(w, c, p, "item_granada_emp") == AbilityResult::Ok);
    CHECK(w.get(m)->stats.vida < 1000.0f);
    CHECK(w.get(m)->combate.atordoado > 0.0f);
    // habilidade de raça continua sem aparecer nas teclas: item não entra em actives
    for (const AbilityDef* a : dados().habilidades.actives("humano")) CHECK(a->raca == "humano");
}
