#include <doctest/doctest.h>

#include <filesystem>
#include <set>

#include "flow/ScreenFlow.hpp"
#include "item/Inventory.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const ItemRegistry& itensReais() {
    static ItemRegistry reg = [] {
        ItemRegistry r;
        std::string err;
        REQUIRE_MESSAGE(r.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/itens.json", &err), err);
        return r;
    }();
    return reg;
}

// Registro pequeno e previsível para as regras de pilha e peso.
ItemRegistry itensTeste() {
    ItemRegistry r;
    const Json j = Json::parse(R"({
        "itens": [
            { "id": "pocao", "tipo": "consumivel", "peso": 0.5, "pilha": 5, "efeito": { "vida": 20 } },
            { "id": "pedra", "tipo": "material", "peso": 10, "pilha": 99 },
            { "id": "espada", "tipo": "arma", "slot": "arma", "peso": 2, "pilha": 9, "bonus": { "dano": 7 } },
            { "id": "machado", "tipo": "arma", "slot": "arma", "peso": 3, "bonus": { "dano": 11 },
              "requisitos": { "racas": ["orc"], "atributos": { "forca": 8 } } },
            { "id": "elmo", "tipo": "armadura", "slot": "cabeca", "peso": 1, "bonus": { "defesa": 2, "vida": 5 },
              "requisitos": { "nivel": 3 } }
        ]
    })");
    REQUIRE(r.loadFromJson(j));
    return r;
}

EquipContext orc() {
    EquipContext c;
    c.racaId = "orc";
    c.atributos.forca = 9;
    return c;
}
} // namespace

TEST_CASE("itens.json: ao menos 10 itens válidos e equipamentos por raça") {
    const ItemRegistry& reg = itensReais();
    REQUIRE(reg.all().size() >= 10);
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    std::set<std::string> ids;
    std::set<std::string> racasComEquip;
    for (const ItemDef& d : reg.all()) {
        CHECK_MESSAGE(ids.insert(d.id).second, "id repetido: " << d.id);
        CHECK(d.pilha >= 1);
        if (d.equipavel()) CHECK(d.pilha == 1);
        for (const std::string& r : d.requisitos.racas) {
            CHECK_MESSAGE(data.racas.find(r), "raça desconhecida em " << d.id << ": " << r);
            racasComEquip.insert(r);
        }
    }
    // Toda raça jogável tem pelo menos um equipamento exclusivo ou permitido.
    for (const RaceDef& r : data.racas.all()) CHECK_MESSAGE(racasComEquip.count(r.id), r.id);
    // Kits iniciais só usam itens que existem e que a raça consegue equipar.
    for (const RaceDef& r : data.racas.all()) {
        EquipContext ctx{r.id, r.atributos, 1};
        for (const ItemQuantity& k : reg.config().kitInicial(r.id)) {
            const ItemDef* d = reg.find(k.id);
            REQUIRE_MESSAGE(d, k.id);
            if (d->equipavel()) CHECK_MESSAGE(checkRequirements(*d, ctx) == EquipResult::Ok, r.id << " -> " << d->id);
        }
    }
}

TEST_CASE("Adicionar, empilhar e remover itens") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 4, 100.0f);
    CHECK(inv.add("pocao", 3) == 3);
    CHECK(inv.add("pocao", 4) == 4);  // completa a pilha de 5 e abre outra com 2
    CHECK(inv.slot(0).qtd == 5);
    CHECK(inv.slot(1).qtd == 2);
    CHECK(inv.count("pocao") == 7);
    CHECK(inv.freeSlots() == 2);
    CHECK(inv.add("inexistente") == 0);

    CHECK(inv.remove("pocao", 3) == 3);  // tira primeiro da pilha do fim
    CHECK(inv.count("pocao") == 4);
    CHECK(inv.slot(1).empty());
    CHECK(inv.removeAt(0, 10) == 4);
    CHECK(inv.slot(0).empty());
    CHECK(inv.remove("pocao", 1) == 0);
}

TEST_CASE("Capacidade de espaços e limite de peso") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 2, 25.0f);
    CHECK(inv.add("pedra", 5) == 2);  // 25 kg: cabem 2 pedras de 10 kg
    CHECK(inv.peso() == doctest::Approx(20.0f));
    CHECK(inv.roomFor("pocao") == 5);   // 5 kg livres; um espaço livre com pilha de 5
    CHECK(inv.add("espada") == 1);      // 22 kg, último espaço
    CHECK(inv.add("pocao") == 0);       // sem espaço
    CHECK(inv.freeSlots() == 0);
}

TEST_CASE("Equipar, trocar e desequipar") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 3, 100.0f);
    inv.add("espada");
    inv.add("machado");
    REQUIRE(inv.equip(0, orc()) == EquipResult::Ok);
    CHECK(inv.equipped(EquipSlot::Arma).id == "espada");
    CHECK(inv.slot(0).empty());
    CHECK(inv.bonus().dano == doctest::Approx(7.0f));

    // Trocar: o machado entra e a espada volta para o espaço dele.
    REQUIRE(inv.equip(1, orc()) == EquipResult::Ok);
    CHECK(inv.equipped(EquipSlot::Arma).id == "machado");
    CHECK(inv.slot(1).id == "espada");
    CHECK(inv.bonus().dano == doctest::Approx(11.0f));
    CHECK(inv.peso() == doctest::Approx(5.0f));  // equipado também pesa

    CHECK(inv.unequip(EquipSlot::Arma));
    CHECK(inv.equipped(EquipSlot::Arma).empty());
    CHECK(inv.count("machado") == 1);
    CHECK_FALSE(inv.unequip(EquipSlot::Arma));
    CHECK(inv.bonus().empty());

    inv.add("pocao");
    const int pocao = 2;
    REQUIRE(inv.slot(pocao).id == "pocao");
    CHECK(inv.equip(pocao, orc()) == EquipResult::NaoEquipavel);
    CHECK(inv.equip(2 + 5, orc()) == EquipResult::EspacoVazio);
}

TEST_CASE("Requisitos de raça, atributo e nível") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 4, 100.0f);
    inv.add("machado");
    inv.add("elmo");
    EquipContext elfo{"elfo", {}, 1};
    CHECK(inv.equip(0, elfo) == EquipResult::RacaIncompativel);
    EquipContext orcFraco = orc();
    orcFraco.atributos.forca = 5;
    CHECK(inv.equip(0, orcFraco) == EquipResult::AtributoInsuficiente);
    CHECK(inv.equip(1, orc()) == EquipResult::NivelInsuficiente);
    EquipContext orcNivel3 = orc();
    orcNivel3.nivel = 3;
    CHECK(inv.equip(1, orcNivel3) == EquipResult::Ok);
    CHECK(inv.bonus().vida == doctest::Approx(5.0f));
    CHECK(inv.slot(0).id == "machado");  // nada mudou com as falhas
}

TEST_CASE("Desequipar com a mochila cheia falha sem perder o item") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 1, 100.0f);
    inv.add("espada");
    REQUIRE(inv.equip(0, orc()) == EquipResult::Ok);
    inv.add("pocao");
    CHECK_FALSE(inv.unequip(EquipSlot::Arma));
    CHECK(inv.equipped(EquipSlot::Arma).id == "espada");
}

TEST_CASE("Usar consumível e moeda") {
    const ItemRegistry reg = itensTeste();
    Inventory inv(&reg, 4, 100.0f);
    inv.add("pocao", 2);
    ItemEffect ef;
    REQUIRE(inv.use(0, &ef));
    CHECK(ef.vida == doctest::Approx(20.0f));
    CHECK(inv.count("pocao") == 1);
    inv.add("pedra");
    CHECK_FALSE(inv.use(1, &ef));

    inv.earn(100);
    CHECK(inv.spend(30));
    CHECK_FALSE(inv.spend(500));
    CHECK(inv.moeda() == 70);
}

TEST_CASE("Kit inicial por raça") {
    const ItemRegistry& reg = itensReais();
    Inventory inv(&reg);
    inv.giveStarterKit("anao");
    CHECK(inv.has("martelo_runico"));
    CHECK(inv.has("nanomedkit", 3));
    CHECK(inv.moeda() == reg.config().moedaInicial);
    Inventory elfo(&reg);
    elfo.giveStarterKit("elfo");
    CHECK(elfo.has("arco_fibra_optica"));
    CHECK_FALSE(elfo.has("martelo_runico"));
}

TEST_CASE("Inventário vai e volta no save e saves antigos continuam abrindo") {
    const ItemRegistry& reg = itensReais();
    Inventory inv(&reg);
    inv.giveStarterKit("anao");
    const int martelo = [&] {
        for (int i = 0; i < inv.capacidade(); ++i) {
            if (inv.slot(i).id == "martelo_runico") return i;
        }
        return -1;
    }();
    REQUIRE(martelo >= 0);
    EquipContext ctx{"anao", {7, 3, 6, 9, 8, 2}, 1};
    REQUIRE(inv.equip(martelo, ctx) == EquipResult::Ok);
    inv.earn(25);

    SaveData s;
    s.nomeJogador = "Brokk";
    s.racaId = "anao";
    s.inventario = inv.toJson();
    const std::string path = (std::filesystem::temp_directory_path() / "warlock_test_inv.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    auto lido = readSave(path, &err);
    REQUIRE_MESSAGE(lido.has_value(), err);
    CHECK(lido->versao == kSaveVersao);
    Inventory inv2(&reg);
    REQUIRE(inv2.fromJson(lido->inventario, &err));
    CHECK(inv2.equipped(EquipSlot::Arma).id == "martelo_runico");
    CHECK(inv2.moeda() == inv.moeda());
    CHECK(inv2.count("nanomedkit") == inv.count("nanomedkit"));
    CHECK(inv2.peso() == doctest::Approx(inv.peso()));
    std::filesystem::remove(path);

    // Save da versão 1 (antes do inventário): abre sem erro e sem bloco de inventário.
    const Json antigo = {
        {"versao", 1},
        {"jogador", {{"nome", "Velho"}, {"raca", "humano"}, {"faccao", ""}}},
        {"mundo", {{"seed", 7}, {"distrito", ""}, {"tempo", 0.0}}},
        {"posicao", {1, 0, 2}},
        {"extra", {{"flags", Json::array()}}},
    };
    const SaveData v1 = saveFromJson(antigo);
    CHECK(v1.versao == 1);
    CHECK(v1.inventario.is_null());
    CHECK(v1.nomeJogador == "Velho");

    // Itens removidos dos dados somem do save sem derrubar a carga.
    Json estranho = inv.toJson();
    estranho["mochila"].push_back({{"espaco", 20}, {"id", "item_que_nao_existe"}, {"qtd", 3}});
    estranho["equipado"]["cabeca"] = "martelo_runico";  // slot errado: ignorado
    Inventory inv3(&reg);
    REQUIRE(inv3.fromJson(estranho));
    CHECK(inv3.count("item_que_nao_existe") == 0);
    CHECK(inv3.equipped(EquipSlot::Cabeca).empty());
}

TEST_CASE("Tela de inventário abre e fecha a partir do jogo") {
    ScreenFlow f;
    CHECK_FALSE(f.handle(FlowEvent::Inventario));  // não abre no menu
    f.handle(FlowEvent::Continuar);
    REQUIRE(f.handle(FlowEvent::Inventario));
    CHECK(f.current() == Screen::Inventario);
    CHECK(f.simulationPaused());
    CHECK_FALSE(f.gameplayActive());
    CHECK(f.handle(FlowEvent::Inventario));  // I de novo fecha
    CHECK(f.current() == Screen::Jogo);
    f.handle(FlowEvent::Inventario);
    CHECK(f.handle(FlowEvent::Voltar));      // Esc também
    CHECK(f.current() == Screen::Jogo);
    f.handle(FlowEvent::Voltar);             // pausa
    CHECK_FALSE(f.handle(FlowEvent::Inventario));
}

// [roupas] #36: roupas e armaduras de itens.json vão para o slot certo, valem
// nos bônus e aparecem nas vestes (o que o personagem desenha no corpo).
TEST_CASE("Roupas e armaduras: equipar, vestir e desequipar") {
    const ItemRegistry& reg = itensReais();
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    auto peca = [](const Outfit& o, EquipSlot s) { return outfitPiece(o, s); };
    int testadas = 0;
    for (const ItemDef& d : reg.all()) {
        if (d.tipo != ItemType::Armadura) continue;
        CAPTURE(d.id);
        const Outfit vazio;
        REQUIRE(peca(vazio, d.slot));  // toda armadura tem slot de corpo
        for (const RaceDef& r : data.racas.all()) {
            EquipContext ctx{r.id, r.atributos, 10};
            ctx.atributos.magia = ctx.atributos.vigor = 20;  // isola a regra de raça
            if (checkRequirements(d, ctx) != EquipResult::Ok) continue;
            Inventory inv(&reg, 4, 100.0f);
            REQUIRE(inv.add(d.id) == 1);
            REQUIRE(inv.equip(0, ctx) == EquipResult::Ok);
            CHECK(inv.equipped(d.slot).id == d.id);
            CHECK(inv.slot(0).empty());
            CHECK(inv.bonus().defesa == doctest::Approx(d.bonus.defesa));
            const Outfit vestes = inv.outfit();
            const WornPiece* w = peca(vestes, d.slot);
            CHECK(w->item == d.id);
            CHECK(w->cor == d.cor);
            REQUIRE(inv.unequip(d.slot));
            CHECK(inv.count(d.id) == 1);
            CHECK(inv.outfit().empty());
            CHECK(inv.bonus().empty());
            ++testadas;
        }
    }
    CHECK(testadas > 20);
}

TEST_CASE("Vestes: cabeça, torso e pernas juntos; trocar a peça troca a cor") {
    const ItemRegistry& reg = itensReais();
    EquipContext humano{"humano", {}, 10};
    Inventory inv(&reg, 6, 100.0f);
    for (const char* id : {"visor_hud", "jaqueta_kevlar", "calca_tatica", "capacete_neural"}) REQUIRE(inv.add(id) == 1);
    REQUIRE(inv.equip(0, humano) == EquipResult::Ok);
    REQUIRE(inv.equip(1, humano) == EquipResult::Ok);
    REQUIRE(inv.equip(2, humano) == EquipResult::Ok);
    Outfit o = inv.outfit();
    CHECK(o.cabeca.item == "visor_hud");
    CHECK(o.torso.item == "jaqueta_kevlar");
    CHECK(o.pernas.item == "calca_tatica");
    // Capacete no lugar do visor: o visor volta para a mochila.
    REQUIRE(inv.equip(3, humano) == EquipResult::Ok);
    o = inv.outfit();
    CHECK(o.cabeca.item == "capacete_neural");
    CHECK(o.cabeca.cor == reg.find("capacete_neural")->cor);
    CHECK(inv.count("visor_hud") == 1);
}

TEST_CASE("[#189] mochila vestida dá espaços e só sai se o conteúdo couber") {
    ItemRegistry reg;
    REQUIRE(reg.loadFromJson(Json::parse(R"({
        "inventario": { "capacidade": 4, "peso_max": 100 },
        "itens": [
            { "id": "mochila", "tipo": "armadura", "slot": "costas", "peso": 1, "espacos": 2 },
            { "id": "capa", "tipo": "armadura", "slot": "costas", "peso": 1 },
            { "id": "pedra", "tipo": "material", "peso": 1 }
        ]
    })")));
    const EquipContext ctx = orc();
    Inventory inv(&reg);
    inv.add("mochila");
    REQUIRE(inv.equip(0, ctx) == EquipResult::Ok);
    CHECK(inv.capacidade() == 6);

    // o que estiver nos espaços extras desce para os vagos ao tirar a mochila
    REQUIRE(inv.add("pedra", 3) == 3);
    REQUIRE(inv.moveSlot(2, 5));
    REQUIRE(inv.unequip(EquipSlot::Costas));
    CHECK(inv.capacidade() == 4);
    CHECK(inv.count("pedra") == 3);
    CHECK(inv.count("mochila") == 1);

    // conteúdo que não cabe sem a mochila: nada muda (tirar ou trocar)
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == "mochila") REQUIRE(inv.equip(i, ctx) == EquipResult::Ok);
    }
    REQUIRE(inv.add("pedra", 2) == 2);
    REQUIRE(inv.add("capa") == 1);
    CHECK_FALSE(inv.unequip(EquipSlot::Costas));
    int capa = -1;
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == "capa") capa = i;
    }
    CHECK(inv.equip(capa, ctx) == EquipResult::SemEspaco);
    CHECK(inv.capacidade() == 6);
    CHECK(inv.equipped(EquipSlot::Costas).id == "mochila");
    CHECK(inv.count("pedra") == 5);
    CHECK(inv.count("capa") == 1);

    // o save devolve os espaços extras no lugar; clear() volta à base
    Inventory outro(&reg);
    REQUIRE(outro.fromJson(inv.toJson()));
    CHECK(outro.capacidade() == 6);
    for (int i = 0; i < 6; ++i) CHECK(outro.slot(i).id == inv.slot(i).id);
    outro.clear();
    CHECK(outro.capacidade() == 4);
}
