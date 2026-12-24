#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <set>

#include "item/Inventory.hpp"
#include "npc/NpcSystem.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const std::string kAssets = WARLOCK_TEST_ASSETS;

const GameData& dadosReais() {
    static GameData data = [] {
        GameData d;
        REQUIRE(d.loadAll(kAssets));
        return d;
    }();
    return data;
}

// Registro pequeno para as regras de conjunto.
ItemRegistry registroConjunto() {
    ItemRegistry r;
    REQUIRE(r.loadFromJson(Json::parse(R"({
        "itens": [
            { "id": "elmo_x", "tipo": "armadura", "slot": "cabeca", "peso": 1, "bonus": { "defesa": 1 } },
            { "id": "peito_x", "tipo": "armadura", "slot": "torso", "peso": 1, "bonus": { "defesa": 2 } },
            { "id": "botas_x", "tipo": "armadura", "slot": "pernas", "peso": 1, "bonus": { "defesa": 1 } },
            { "id": "peito_y", "tipo": "armadura", "slot": "torso", "peso": 1, "bonus": { "defesa": 2 }, "tinta_base": [10, 20, 30] },
            { "id": "tinta_azul", "tipo": "consumivel", "peso": 0.1, "pilha": 5, "efeito": { "tinta": [0, 0, 255] } },
            { "id": "solvente", "tipo": "consumivel", "peso": 0.1, "pilha": 5, "efeito": { "limpar_tinta": true } }
        ]
    })")));
    REQUIRE(r.appendSetsFromJson(Json::parse(R"({
        "conjuntos": [
            { "id": "set_x", "nome": "Conjunto X", "pecas": ["elmo_x", "peito_x", "botas_x"],
              "bonus": [ { "pecas": 3, "defesa": 10, "vida": 20 }, { "pecas": 2, "dano": 3 } ] }
        ]
    })")));
    return r;
}

void equipaTudo(Inventory& inv, std::initializer_list<const char*> ids) {
    const EquipContext ctx{"humano", Attributes{}, 1};
    for (const char* id : ids) {
        REQUIRE(inv.add(id) == 1);
        for (int i = 0; i < inv.capacidade(); ++i) {
            if (inv.slot(i).id == id) {
                REQUIRE(inv.equip(i, ctx) == EquipResult::Ok);
                break;
            }
        }
    }
}
} // namespace

TEST_CASE("conjunto: bônus entram aos 2 e aos 3 pedaços e somem ao desequipar") {
    const ItemRegistry reg = registroConjunto();
    Inventory inv(&reg, 10, 100.0f);
    CHECK(reg.find("peito_x")->conjunto == "set_x");
    CHECK(reg.sets().front().bonus.front().pecas == 2);  // ordenado

    equipaTudo(inv, {"elmo_x"});
    CHECK(inv.setCount("set_x") == 1);
    CHECK(inv.bonus().defesa == doctest::Approx(1.0f));
    CHECK(inv.bonus().dano == doctest::Approx(0.0f));

    equipaTudo(inv, {"peito_x"});
    CHECK(inv.setCount("set_x") == 2);
    CHECK(inv.bonus().defesa == doctest::Approx(3.0f));
    CHECK(inv.bonus().dano == doctest::Approx(3.0f));  // degrau de 2 peças

    equipaTudo(inv, {"botas_x"});
    CHECK(inv.bonus().defesa == doctest::Approx(4.0f + 10.0f));  // acumulado: peças + degrau de 3
    CHECK(inv.bonus().vida == doctest::Approx(20.0f));
    CHECK(inv.bonus().dano == doctest::Approx(3.0f));

    CHECK(inv.unequip(EquipSlot::Pernas));
    CHECK(inv.bonus().defesa == doctest::Approx(3.0f));
    CHECK(inv.bonus().vida == doctest::Approx(0.0f));
    CHECK(inv.unequip(EquipSlot::Cabeca));
    CHECK(inv.bonus().dano == doctest::Approx(0.0f));
}

TEST_CASE("conjunto: peça de outro conjunto ou sem conjunto não conta") {
    const ItemRegistry reg = registroConjunto();
    Inventory inv(&reg, 10, 100.0f);
    equipaTudo(inv, {"elmo_x", "peito_y"});  // peito_y não pertence ao conjunto
    CHECK(inv.setCount("set_x") == 1);
    CHECK(inv.bonus().dano == doctest::Approx(0.0f));
}

TEST_CASE("conjunto: dados rejeitam peça inexistente e id duplicado") {
    ItemRegistry reg = registroConjunto();
    std::string err;
    CHECK_FALSE(reg.appendSetsFromJson(Json::parse(R"({"conjuntos":[{"id":"ruim","pecas":["nao_existe"]}]})"), &err));
    CHECK_FALSE(err.empty());
    CHECK_FALSE(reg.appendSetsFromJson(Json::parse(R"({"conjuntos":[{"id":"set_x","pecas":["elmo_x"]}]})"), &err));
}

TEST_CASE("tintura: pinta peças vestidas, persiste no save e some ao trocar a peça") {
    const ItemRegistry reg = registroConjunto();
    Inventory inv(&reg, 10, 100.0f);
    inv.add("tinta_azul", 2);
    int slotTinta = -1;
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == "tinta_azul") slotTinta = i;
    }
    ItemEffect ef;
    CHECK_FALSE(inv.use(slotTinta, &ef));  // nada vestido: não gasta
    CHECK(inv.count("tinta_azul") == 2);

    equipaTudo(inv, {"peito_x"});
    CHECK_FALSE(inv.outfit().torso.tingida);
    REQUIRE(inv.use(slotTinta, &ef));
    CHECK(inv.count("tinta_azul") == 1);
    CHECK(inv.dyed(EquipSlot::Torso));
    const Outfit o = inv.outfit();
    CHECK(o.torso.tingida);
    CHECK(o.torso.tinta == std::array<uint8_t, 3>{0, 0, 255});
    CHECK(o.cabeca.empty());

    Inventory volta(&reg, 10, 100.0f);
    REQUIRE(volta.fromJson(inv.toJson()));
    CHECK(volta.outfit().torso.tinta == std::array<uint8_t, 3>{0, 0, 255});

    // save de antes da mudança (sem "tintas") continua abrindo
    Json antigo = inv.toJson();
    antigo.erase("tintas");
    Inventory velho(&reg, 10, 100.0f);
    REQUIRE(velho.fromJson(antigo));
    CHECK(velho.outfit().torso.item == "peito_x");
    CHECK_FALSE(velho.outfit().torso.tingida);

    // solvente limpa; trocar a peça também
    inv.add("solvente");
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == "solvente") slotTinta = i;
    }
    REQUIRE(inv.use(slotTinta, &ef));
    CHECK_FALSE(inv.dyed(EquipSlot::Torso));
}

TEST_CASE("roupa: tinta de fábrica da variante e brilho por raridade") {
    const GameData& g = dadosReais();
    const WornPiece comum = wornPieceFor(*g.itens.find("jaqueta_kevlar"));
    CHECK(comum.brilho == doctest::Approx(0.0f));
    CHECK_FALSE(comum.tingida);
    const WornPiece epico = wornPieceFor(*g.itens.find("sobretudo_aurora"));
    CHECK(epico.tingida);
    CHECK(epico.brilho > 0.0f);
    CHECK_FALSE(epico.pulsa);
    CHECK(epico.pasta() == "sobretudo_runico");  // variante de cor do modelo existente
    const WornPiece lenda = wornPieceFor(*g.itens.find("manto_convergencia"));
    CHECK(lenda.pulsa);
}

TEST_CASE("conjuntos reais: raças, estilos, peças e bônus válidos") {
    const GameData& g = dadosReais();
    std::set<std::string> racasComConjunto;
    std::set<std::string> estilos;
    for (const ItemSetDef& s : g.itens.sets()) {
        INFO(s.id);
        CHECK(s.pecas.size() >= 4);
        CHECK_FALSE(s.lore.empty());
        // bônus aos 2, aos 3 e com todas as peças
        REQUIRE(s.bonus.size() >= 3);
        CHECK(s.bonus[0].pecas == 2);
        CHECK(s.bonus[1].pecas == 3);
        CHECK(s.bonus.back().pecas == static_cast<int>(s.pecas.size()));
        std::set<EquipSlot> slots;
        for (const std::string& p : s.pecas) {
            const ItemDef* d = g.itens.find(p);
            REQUIRE(d);
            CHECK(d->tipo == ItemType::Armadura);
            CHECK(slots.insert(d->slot).second);  // uma peça por slot
            CHECK(d->conjunto == s.id);
        }
        if (!s.raca.empty()) racasComConjunto.insert(s.raca);
        estilos.insert(s.estilo);
    }
    for (const char* r : {"humano", "elfo", "anao", "orc", "androide", "ia_holografica"}) CHECK(racasComConjunto.count(r));
    CHECK(estilos.count("cyberpunk"));
    CHECK(estilos.count("arcano"));
    CHECK(g.itens.sets().size() >= 5);
}

TEST_CASE("roupas: ao menos um épico e um lendário por slot de armadura") {
    const GameData& g = dadosReais();
    for (EquipSlot es : kBodySlots) {
        bool epico = false, lendario = false;
        for (const ItemDef& d : g.itens.all()) {
            if (d.tipo != ItemType::Armadura || d.slot != es) continue;
            epico = epico || d.raridade == Rarity::Epico;
            lendario = lendario || d.raridade == Rarity::Lendario;
        }
        INFO(equipSlotId(es));
        CHECK(epico);
        CHECK(lendario);
    }
}

// Sem lista de exceções: item novo sem o .glb de alguma raça que pode vesti-lo derruba este teste.
TEST_CASE("roupas: todo item de armadura tem modelo 3D para as raças que o vestem") {
    const GameData& g = dadosReais();
    int conferidos = 0;
    for (const ItemDef& d : g.itens.all()) {
        if (d.tipo != ItemType::Armadura) continue;
        for (const RaceDef& r : g.racas.all()) {
            const auto& racas = d.requisitos.racas;
            if (!racas.empty() && std::find(racas.begin(), racas.end(), r.id) == racas.end()) continue;
            const std::string arq = kAssets + "/models/outfits/" + wornPieceFor(d).pasta() + "/" + r.id + ".glb";
            INFO(d.id << " / " << r.id << " -> " << arq);
            CHECK(std::filesystem::exists(arq));
            ++conferidos;
        }
    }
    CHECK(conferidos > 150);
}

TEST_CASE("mãos, pés e costas: equipam, aparecem no corpo, voltam do save e desequipam") {
    const GameData& g = dadosReais();
    Inventory inv(&g.itens);
    equipaTudo(inv, {"luvas_taticas", "coturno_rua", "capa_vigia"});
    const Outfit o = inv.outfit();
    CHECK(o.maos.item == "luvas_taticas");
    CHECK(o.pes.item == "coturno_rua");
    CHECK(o.costas.item == "capa_vigia");
    CHECK(o.pernas.empty());
    REQUIRE(inv.dye({10, 200, 90}));

    Inventory volta(&g.itens);
    REQUIRE(volta.fromJson(inv.toJson()));
    for (EquipSlot es : {EquipSlot::Maos, EquipSlot::Pes, EquipSlot::Costas}) {
        INFO(equipSlotId(es));
        CHECK(volta.equipped(es).id == inv.equipped(es).id);
        CHECK(volta.dyeColor(es) == std::array<uint8_t, 3>{10, 200, 90});
        CHECK(outfitPiece(volta.outfit(), es)->tingida);
        REQUIRE(volta.unequip(es));
        CHECK_FALSE(volta.dyed(es));
    }
    CHECK(volta.outfit().empty());
}

TEST_CASE("save antigo: botas que ocupavam o slot de pernas vão para os pés sem se perder") {
    const GameData& g = dadosReais();
    auto abre = [&](const char* json) {
        Inventory inv(&g.itens);
        REQUIRE(inv.fromJson(Json::parse(json)));
        return inv;
    };
    // botas no slot antigo: mudam de slot com a tinta, e as pernas recebem a calça comum
    const Inventory botas = abre(R"({"formato":2,"mochila":[],"equipado":{"pernas":"grevas_aurora","torso":"jaqueta_kevlar"},
                                     "tintas":{"pernas":[1,2,3]}})");
    CHECK(botas.equipped(EquipSlot::Pes).id == "grevas_aurora");
    CHECK(botas.dyeColor(EquipSlot::Pes) == std::array<uint8_t, 3>{1, 2, 3});
    CHECK_FALSE(botas.dyed(EquipSlot::Pernas));
    CHECK(botas.equipped(EquipSlot::Pernas).id == "calca_tatica");
    CHECK(botas.equipped(EquipSlot::Torso).id == "jaqueta_kevlar");
    // calça continua nas pernas e os pés ganham o coturno (o modelo antigo da calça trazia as botas)
    const Inventory calca = abre(R"({"formato":2,"mochila":[],"equipado":{"pernas":"calca_tatica"},"tintas":{"pernas":[4,5,6]}})");
    CHECK(calca.equipped(EquipSlot::Pernas).id == "calca_tatica");
    CHECK(calca.dyeColor(EquipSlot::Pernas) == std::array<uint8_t, 3>{4, 5, 6});
    CHECK(calca.equipped(EquipSlot::Pes).id == "coturno_rua");
    // quem não vestia nada nas pernas segue sem; save novo não ganha peça de graça
    CHECK(abre(R"({"formato":2,"mochila":[],"equipado":{}})").equipped(EquipSlot::Pes).empty());
    CHECK(abre(R"({"formato":3,"mochila":[],"equipado":{"pernas":"calca_tatica"}})").equipped(EquipSlot::Pes).empty());
}

TEST_CASE("NPCs: corpo-base sai vestido e modelo próprio fica como está") {
    const GameData& g = dadosReais();
    for (const char* raca : {"humano", "elfo", "anao", "orc"}) {
        for (const char* mundo : {"nexo", "eldoria"}) {
            INFO(raca << " " << mundo);
            const Outfit o = g.itens.npcOutfit(raca, mundo, 7);
            CHECK_FALSE(o.torso.empty());
            CHECK_FALSE(o.pernas.empty());
            CHECK_FALSE(o.pes.empty());
        }
    }
    CHECK(g.itens.npcOutfit("robo", "nexo", 1).empty());
}
