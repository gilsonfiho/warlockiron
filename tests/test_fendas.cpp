#include <doctest/doctest.h>

#include <map>
#include <set>

#include "combat/CombatSystem.hpp"
#include "glossary/Glossary.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "rift/RiftSystem.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

struct Cena {
    World world{11};
    NpcSystem npcs{11};
    CombatSystem combat;
    MobSystem mobs{11};
    RiftSystem rift{11};
    std::vector<RiftEvent> eventos;

    Cena() {
        world.setData(&data());
        npcs.setCombat(&combat);
        mobs.setData(&data().mobs, &data().drops);
        mobs.setPointFn([](const std::string&, Random& r) { return Vec3{r.range(-5, 5), 0, r.range(-5, 5)}; });
        rift.setData(&data().eventos, &data().mobs, &data().drops);
        rift.setSites({{{300, 1.5f, 0}, "Centro Neon", 0}, {{-300, 1.5f, 0}, "Zona Industrial", 1}});
        world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
        rift.reset(5);
    }

    void step(float seconds) {
        const int n = static_cast<int>(seconds * 30.0f);
        for (int i = 0; i < n; ++i) {
            const float dt = 1.0f / 30.0f;
            combat.update(world, dt);
            world.update(dt);
            for (const CombatEvent& ev : combat.takeEvents()) mobs.onDeath(world, ev);
            mobs.update(world, npcs, dt);
            rift.update(world, mobs, npcs, dt);
            for (auto& e : rift.takeEvents()) eventos.push_back(std::move(e));
        }
    }

    void matarTodos() {
        for (const ActiveRift& a : rift.ativas()) {
            for (EntityId id : a.onda) {
                if (Entity* e = world.get(id)) combat.applyDamage(world, *e, 1.0e6f, world.playerId());
            }
        }
    }
};
} // namespace

TEST_CASE("eventos.json: fendas válidas, cada mundo e cada origem cobertos") {
    const GameData& d = data();
    REQUIRE(d.eventos.size() >= 3);
    std::set<std::string> mundos;
    std::set<MobOrigin> origens;
    for (const RiftDef& f : d.eventos.all()) {
        INFO("fenda " << f.id);
        mundos.insert(f.mundo);
        origens.insert(f.origem);
        CHECK(d.mundos.find(f.mundo) != nullptr);
        CHECK_FALSE(f.onda.empty());
        CHECK(f.recompensa.xp > 0);
        CHECK(d.drops.find(f.recompensa.drops) != nullptr);
        for (const RiftWaveEntry& w : f.onda) {
            const MobDef* m = d.mobs.find(w.mob);
            REQUIRE(m);
            // A onda é do outro mundo ou híbrida: nunca é nativa do mundo onde abre.
            if (f.origem != MobOrigin::Hibrido) CHECK(m->origem == f.origem);
        }
    }
    CHECK(mundos.count("nexo") == 1);
    CHECK(mundos.count("eldoria") == 1);
    CHECK(origens.size() == 3);
}

TEST_CASE("mobs.json: todos têm origem e há 3+ mobs novos de cada lado") {
    const GameData& d = data();
    std::map<MobOrigin, int> porOrigem;
    for (const MobDef& m : d.mobs.all()) {
        porOrigem[m.origem]++;
        CHECK(d.drops.find(m.drops) != nullptr);
    }
    CHECK(porOrigem[MobOrigin::Arcano] >= 7);       // 4 de Eldoria + 3 novos
    CHECK(porOrigem[MobOrigin::Tecnologico] >= 7);  // 4 da cidade + 3 novos
    CHECK(porOrigem[MobOrigin::Hibrido] >= 8);      // 5 da cidade + 3 novos
    for (const char* id : {"arauto_runico", "sentinela_da_fenda", "tecnomago_rompido"}) {
        INFO(id);
        CHECK(d.mobs.find(id) != nullptr);
    }
}

TEST_CASE("eventos.json rejeita mob desconhecido, origem inválida e intervalo ao contrário") {
    const MobDatabase& mobs = data().mobs;
    std::string err;
    RiftDatabase db;
    Json mobRuim = Json::parse(R"({"fendas":[{"id":"x","onda":[{"mob":"nao_existe"}]}]})");
    CHECK_FALSE(db.loadFromJson(mobRuim, mobs, &err));
    CHECK(err.find("nao_existe") != std::string::npos);
    Json origemRuim = Json::parse(R"({"fendas":[{"id":"x","origem":"lua","onda":[{"mob":"drone_vigia"}]}]})");
    CHECK_FALSE(db.loadFromJson(origemRuim, mobs, &err));
    Json intervalo = Json::parse(R"({"regras":{"intervalo_min":50,"intervalo_max":10},
        "fendas":[{"id":"x","onda":[{"mob":"drone_vigia"}]}]})");
    CHECK_FALSE(db.loadFromJson(intervalo, mobs, &err));
    Json ok = Json::parse(R"({"fendas":[{"id":"x","onda":[{"mob":"drone_vigia","min":2,"max":3}]}]})");
    CHECK(db.loadFromJson(ok, mobs, &err));
    CHECK(db.size() == 1);
}

TEST_CASE("timer: nada abre antes da primeira espera e chance 0 nunca abre") {
    Cena c;
    c.rift.setRealm("nexo");
    const float espera = data().eventos.regras().primeiraEspera;
    c.step(espera - 5.0f);
    CHECK_FALSE(c.rift.aberta());
    CHECK(c.eventos.empty());
    // Dados com chance 0: o sorteio roda e nunca abre.
    RiftDatabase zero;
    std::string err;
    REQUIRE(zero.loadFromJson(Json::parse(R"({"regras":{"primeira_espera":1,"intervalo_min":2,"intervalo_max":3,"chance":0},
        "fendas":[{"id":"x","mundo":"nexo","onda":[{"mob":"drone_vigia"}]}]})"), data().mobs, &err));
    Cena z;
    z.rift.setData(&zero, &data().mobs, &data().drops);
    z.rift.reset(3);
    z.step(60.0f);
    CHECK_FALSE(z.rift.aberta());
}

TEST_CASE("timer: depois da espera a fenda abre longe do jogador, só do mundo atual") {
    Cena c;
    c.rift.setRealm("nexo");
    // chance 1 para o teste ser determinístico
    RiftDatabase db;
    std::string err;
    REQUIRE(db.loadFromJson(Json::parse(R"({"regras":{"primeira_espera":2,"intervalo_min":30,"intervalo_max":30,"chance":1,"duracao":100},
        "fendas":[{"id":"a_nexo","mundo":"nexo","origem":"arcano","onda":[{"mob":"goblin_incendiario","min":3,"max":3}]},
                  {"id":"a_eldoria","mundo":"eldoria","origem":"tecnologico","onda":[{"mob":"drone_cacador"}]}]})"),
                           data().mobs, &err));
    c.rift.setData(&db, &data().mobs, &data().drops);
    c.rift.reset(9);
    c.step(4.0f);
    REQUIRE(c.rift.aberta());
    const ActiveRift& a = c.rift.ativas().front();
    CHECK(a.def->id == "a_nexo");
    CHECK(a.onda.size() == 3);
    REQUIRE(c.eventos.size() == 1);
    CHECK(c.eventos[0].tipo == RiftEvent::Tipo::Abriu);
    CHECK(distanceXZ(a.site.pos, c.world.player()->pos) >= db.regras().distanciaMinJogador);
    for (EntityId id : a.onda) {
        const Entity* e = c.world.get(id);
        REQUIRE(e);
        CHECK(distanceXZ(e->pos, a.site.pos) <= db.regras().raioOnda + 0.5f);
        CHECK(c.mobs.find(id) != nullptr);  // mob de verdade: XP e saque pelo MobSystem
    }
    // Máximo simultâneo: com uma aberta, não abre outra.
    c.step(60.0f);
    CHECK(c.rift.ativas().size() == 1);
}

TEST_CASE("derrotar a onda fecha a fenda com XP, saque e re-arma o timer") {
    Cena c;
    c.rift.setRealm("nexo");
    c.rift.setEnabled(false);
    REQUIRE(c.rift.open(c.world, c.mobs, c.npcs, "fenda_arcana", 0));
    REQUIRE(c.rift.aberta());
    const int total = c.rift.ativas().front().total;
    CHECK(c.rift.restantes(c.world, c.rift.ativas().front()) == total);
    c.matarTodos();
    c.step(0.5f);
    CHECK_FALSE(c.rift.aberta());
    REQUIRE(c.eventos.size() == 2);
    const RiftEvent& fim = c.eventos[1];
    CHECK(fim.tipo == RiftEvent::Tipo::Fechou);
    CHECK(fim.xp == data().eventos.find("fenda_arcana")->recompensa.xp);
    bool fragmento = false;
    for (const DropRoll& r : fim.itens) fragmento = fragmento || r.item == "fragmento_de_fenda";
    CHECK(fragmento);  // chance 1.0 na tabela
    CHECK(c.rift.fechadas() == 1);
    CHECK(c.rift.proximaEm() >= data().eventos.regras().intervaloMin);
    // Cada morte rendeu XP e saque normal do mob.
    CHECK(c.mobs.takeRewards().size() == static_cast<size_t>(total));
}

TEST_CASE("matar só o guardião fecha a fenda") {
    Cena c;
    c.rift.setRealm("nexo");
    c.rift.setEnabled(false);
    RiftDatabase db;
    std::string err;
    REQUIRE(db.loadFromJson(Json::parse(R"({"fendas":[{"id":"g","mundo":"nexo","onda":[{"mob":"goblin_incendiario","min":2,"max":2}],
        "guardiao":{"mob":"arauto_runico","chance":1},"recompensa":{"xp":10}}]})"), data().mobs, &err));
    c.rift.setData(&db, &data().mobs, &data().drops);
    REQUIRE(c.rift.open(c.world, c.mobs, c.npcs, "g", 0));
    const ActiveRift& a = c.rift.ativas().front();
    REQUIRE(a.guardiao != kInvalidEntity);
    CHECK(c.eventos.empty());
    Entity* boss = c.world.get(a.guardiao);
    REQUIRE(boss);
    c.combat.applyDamage(c.world, *boss, 1.0e6f, c.world.playerId());
    c.step(0.2f);
    CHECK_FALSE(c.rift.aberta());
    CHECK(c.eventos.back().tipo == RiftEvent::Tipo::Fechou);
}

TEST_CASE("o tempo acaba: a fenda expira sem recompensa e a onda some") {
    Cena c;
    c.rift.setRealm("nexo");
    c.rift.setEnabled(false);
    REQUIRE(c.rift.open(c.world, c.mobs, c.npcs, "fenda_arcana", 1));
    const std::vector<EntityId> onda = c.rift.ativas().front().onda;
    c.step(data().eventos.regras().duracao + 2.0f);
    CHECK_FALSE(c.rift.aberta());
    REQUIRE_FALSE(c.eventos.empty());
    CHECK(c.eventos.back().tipo == RiftEvent::Tipo::Expirou);
    CHECK(c.eventos.back().xp == 0);
    CHECK(c.rift.fechadas() == 0);
    c.step(1.0f);
    for (EntityId id : onda) CHECK(c.world.get(id) == nullptr);
    CHECK(c.mobs.instances().empty());
}

TEST_CASE("fenda sem portal ou de outro mundo não abre") {
    Cena c;
    c.rift.setRealm("eldoria");
    c.rift.setEnabled(false);
    CHECK_FALSE(c.rift.open(c.world, c.mobs, c.npcs, "nao_existe", 0));
    c.rift.setSites({});
    CHECK_FALSE(c.rift.open(c.world, c.mobs, c.npcs, "fenda_tecnologica"));
}

TEST_CASE("glossário mostra a origem de cada criatura") {
    Glossary g;
    g.discoverMob("drone_cacador");
    g.discoverMob("lobo_espectral");
    g.discoverMob("elemental_neon");
    const auto entradas = g.entries(data(), GlossaryCategory::Mobs);
    std::map<std::string, std::string> origem;
    for (const GlossaryEntry& e : entradas) {
        if (!e.revelado) continue;
        for (const auto& [k, v] : e.detalhes) {
            if (k == "Origem") origem[e.id] = v;
        }
    }
    CHECK(origem["drone_cacador"] == "Tecnológico");
    CHECK(origem["lobo_espectral"] == "Arcano");
    CHECK(origem["elemental_neon"] == "Híbrido");
}

TEST_CASE("portais instáveis são os preferidos e os selados nunca abrem fenda") {
    Cena c;
    c.rift.setRealm("nexo");
    c.rift.setEnabled(false);
    RiftDatabase db;
    std::string err;
    REQUIRE(db.loadFromJson(Json::parse(R"({"regras":{"preferencia_instavel":1,"max_simultaneas":1},
        "fendas":[{"id":"x","mundo":"nexo","onda":[{"mob":"goblin_incendiario"}]}]})"), data().mobs, &err));
    c.rift.setData(&db, &data().mobs, &data().drops);
    RiftSite estavel{{300, 1, 0}, "A", 0};
    RiftSite instavel{{-300, 1, 0}, "B", 1};
    instavel.instavel = true;
    RiftSite selado{{0, 1, 300}, "C", 2};
    selado.selado = true;
    for (int i = 0; i < 12; ++i) {
        Cena d;
        d.rift.setRealm("nexo");
        d.rift.setEnabled(false);
        d.rift.setData(&db, &data().mobs, &data().drops);
        d.rift.reset(100 + static_cast<uint64_t>(i));
        d.rift.setSites({estavel, instavel, selado});
        REQUIRE(d.rift.open(d.world, d.mobs, d.npcs, "x"));
        CHECK(d.rift.ativas().front().site.portal == 1);
    }
    // Sem instável livre, abre no estável; só com selado, não abre.
    c.rift.setSites({estavel, selado});
    c.rift.reset(3);
    REQUIRE(c.rift.open(c.world, c.mobs, c.npcs, "x"));
    CHECK(c.rift.ativas().front().site.portal == 0);
    Cena e;
    e.rift.setRealm("nexo");
    e.rift.setData(&db, &data().mobs, &data().drops);
    e.rift.setSites({selado});
    CHECK_FALSE(e.rift.open(e.world, e.mobs, e.npcs, "x"));
}
