// [armas] Arma equipada no combate: dano, estilo de golpes (espada), defesa e
// os dados das armas em itens.json e combate.json.
#include <doctest/doctest.h>

#include <filesystem>

#include "combat/CombatSystem.hpp"
#include "item/Inventory.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

struct Arena {
    World w{11};
    CombatSystem c;
    EntityId pid = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    Arena() {
        w.setData(&dados());
        pid = w.spawnCharacter("Jogador", "humano", EntityKind::Player, Vec3{0, 0, 0}, 0.0f);
        alvo = w.spawnCharacter("Sucata", "androide", EntityKind::Npc, Vec3{0, 0, 1.2f}, kPi);
        w.get(alvo)->stats.vida = w.get(alvo)->stats.vidaMax = 1e6f;
    }
    Entity& p() { return *w.get(pid); }
    void empunhar(const std::string& item) {
        const ItemDef* d = dados().itens.find(item);
        REQUIRE(d);
        p().combate.arma = d->armaCombate;
        p().combate.bonusDano = d->bonus.dano;
        p().empunhada = d->visual;
    }
    void esperaRecarga() {
        while (p().combate.recarga > 0.0f) c.update(w, 1.0f / 60.0f);
        p().stats.energia = p().stats.energiaMax;
    }
    float golpe(AttackInput in) {
        const float antes = w.get(alvo)->stats.vida;
        const float mira = 0.0f;
        bool golpeou = false;
        c.attack(w, pid, &mira, &golpeou, in);
        CHECK(golpeou);
        return antes - w.get(alvo)->stats.vida;
    }
};
} // namespace

TEST_CASE("toda arma de itens.json tem arma de combate e modelo na pasta de assets") {
    int armas = 0;
    for (const ItemDef& d : dados().itens.all()) {
        if (d.tipo != ItemType::Arma) continue;
        ++armas;
        CHECK_MESSAGE(dados().combate.find(d.armaCombate), d.id);
        REQUIRE_MESSAGE(!d.visual.empty(), d.id);
        CHECK_MESSAGE(std::filesystem::exists(std::filesystem::u8path(std::string(WARLOCK_TEST_ASSETS) + "/" + d.visual.modelo)), d.visual.modelo);
        CHECK(!d.visual.golpe.empty());
    }
    CHECK(armas >= 8);
    CHECK(dados().itens.all().size() >= 40);  // #19
    CHECK(dados().itens.find("lamina_eclipse")->raridade == Rarity::Lendario);
}

TEST_CASE("espada equipada: golpes de espada, mais dano que o murro e combos próprios") {
    Arena a;
    const float murro = a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "soco");
    for (int i = 0; i < 180; ++i) a.c.update(a.w, 1.0f / 60.0f);
    a.p().stats.energia = a.p().stats.energiaMax;

    a.empunhar("espada_neon");
    const float corte = a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "corte");
    CHECK(isWeaponStrike(static_cast<StrikeAnim>(a.p().combate.golpeAnim)));
    CHECK(corte > murro);
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "corte_reverso");  // corte duplo
    a.esperaRecarga();
    a.golpe(AttackInput::Leve);
    CHECK(a.p().combate.golpe == "corte_giratorio");  // dança da lâmina
    CHECK(a.p().combate.golpeAnim == static_cast<uint8_t>(StrikeAnim::CorteGiratorio));

    for (int i = 0; i < 180; ++i) a.c.update(a.w, 1.0f / 60.0f);
    a.p().stats.energia = a.p().stats.energiaMax;
    a.golpe(AttackInput::Forte);
    CHECK(a.p().combate.golpe == "corte_pesado");
    a.esperaRecarga();
    a.golpe(AttackInput::Forte);
    CHECK(a.p().combate.golpe == "estocada");  // investida
}

TEST_CASE("pistola acerta de longe; a espada não") {
    Arena a;
    a.w.get(a.alvo)->pos = Vec3{0, 0, 8.0f};
    a.empunhar("espada_neon");
    const float mira = 0.0f;
    bool golpeou = false;
    CHECK(a.c.attack(a.w, a.pid, &mira, &golpeou, AttackInput::Leve) == kInvalidEntity);
    a.esperaRecarga();
    a.empunhar("pistola_neon");
    CHECK(a.c.attack(a.w, a.pid, &mira, &golpeou, AttackInput::Leve) == a.alvo);
    CHECK(a.p().combate.golpeAnim == static_cast<uint8_t>(StrikeAnim::Tiro));
}

TEST_CASE("defesa do equipamento reduz o dano recebido, com teto") {
    Arena a;
    Entity& alvo = *a.w.get(a.alvo);
    const float sem = a.c.computeDamage(a.w, a.p(), alvo);
    alvo.combate.defesa = 10.0f;
    const float com = a.c.computeDamage(a.w, a.p(), alvo);
    CHECK(com < sem);
    CHECK(com == doctest::Approx(sem * (1.0f - 10.0f * dados().combate.regras.defesaPorPonto)));
    alvo.combate.defesa = 1000.0f;
    CHECK(a.c.computeDamage(a.w, a.p(), alvo) >= sem * (1.0f - dados().combate.regras.defesaMax) - 1e-3f);
}

TEST_CASE("kit inicial: a espada começa na mão e a arma da raça fica na mochila para trocar") {
    Inventory inv(&dados().itens);
    inv.giveStarterKit("humano");
    const RaceDef* r = dados().racas.find("humano");
    REQUIRE(r);
    const EquipContext ctx{"humano", r->atributos, 1};
    for (int i = 0; i < inv.capacidade(); ++i) {
        const ItemDef* d = inv.slot(i).empty() ? nullptr : dados().itens.find(inv.slot(i).id);
        if (d && d->equipavel() && inv.equipped(d->slot).empty()) REQUIRE(inv.equip(i, ctx) == EquipResult::Ok);
    }
    CHECK(inv.equipped(EquipSlot::Arma).id == "espada_neon");
    REQUIRE(inv.has("pistola_neon"));
    int espaco = -1;
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (inv.slot(i).id == "pistola_neon") espaco = i;
    }
    CHECK(inv.equip(espaco, ctx) == EquipResult::Ok);
    CHECK(inv.equipped(EquipSlot::Arma).id == "pistola_neon");
    CHECK(inv.has("espada_neon"));  // a espada volta para a mochila
    CHECK(inv.unequip(EquipSlot::Arma));
    CHECK(inv.equipped(EquipSlot::Arma).empty());
}

TEST_CASE("estilo inexistente ou golpe inexistente no estilo são recusados") {
    CombatDefs d;
    std::string err;
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"armas":[{"id":"x","estilo":"nada"}],
        "golpes":[{"id":"soco"},{"id":"chute"},{"id":"voadora"}]})"), &err));
    CHECK(err.find("estilo") != std::string::npos);
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"armas":[{"id":"x"}],
        "golpes":[{"id":"soco"},{"id":"chute"},{"id":"voadora"}],
        "estilos":[{"id":"espada","leve":"corte"}]})"), &err));
}
