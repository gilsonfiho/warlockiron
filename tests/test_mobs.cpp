#include <doctest/doctest.h>

#include <map>
#include <set>

#include "combat/CombatSystem.hpp"
#include "mob/MobSystem.hpp"
#include "npc/Interaction.hpp"
#include "npc/NpcSystem.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

// Pontos de distrito sem cidade: cada distrito é uma faixa larga de chão livre.
Vec3 pontoDistrito(const std::string& distrito, Random& r) {
    float base = 0.0f;
    if (distrito == "zona_industrial") base = 300.0f;
    if (distrito == "bosque_sintetico") base = 600.0f;
    return {base + r.range(-80.0f, 80.0f), 0.0f, r.range(-80.0f, 80.0f)};
}

struct Cena {
    World world{7};
    NpcSystem npcs{7};
    CombatSystem combat;
    MobSystem mobs{7};

    Cena() {
        world.setData(&data());
        npcs.setCombat(&combat);
        mobs.setData(&data().mobs, &data().drops);
        mobs.setPointFn(pontoDistrito);
    }

    void step(float seconds) {
        const int n = static_cast<int>(seconds * 60.0f);
        for (int i = 0; i < n; ++i) {
            const float dt = 1.0f / 60.0f;
            npcs.update(world, dt);
            combat.update(world, dt);
            world.update(dt);
            for (const CombatEvent& ev : combat.takeEvents()) mobs.onDeath(world, ev);
            mobs.update(world, npcs, dt);
        }
    }
};
} // namespace

TEST_CASE("mobs.json: 9+ mobs, 3 por distrito, níveis diferentes e referências válidas") {
    const GameData& d = data();
    REQUIRE(d.mobs.size() >= 9);
    std::map<std::string, int> porDistrito;
    std::set<int> niveis;
    std::set<MobType> tipos;
    for (const MobDef& m : d.mobs.all()) {
        INFO("mob " << m.id);
        porDistrito[m.distrito]++;
        niveis.insert(m.nivel);
        tipos.insert(m.tipo);
        CHECK(d.racas.find(m.raca) != nullptr);
        CHECK(m.xp > 0);
        CHECK(!m.descricao.empty());
        CHECK(d.drops.find(m.drops) != nullptr);
        CHECK(m.nivel <= d.progressao.nivelMaximo());
        if (!m.arma.empty()) CHECK(d.combate.find(m.arma) != nullptr);
        CHECK(d.mobs.vidaNoNivel(m) >= m.vida);
    }
    for (const char* dist : {"centro_neon", "zona_industrial", "bosque_sintetico"}) {
        INFO("distrito " << dist);
        CHECK(porDistrito[dist] >= 3);
    }
    CHECK(niveis.size() >= 5);
    CHECK(tipos.size() == 6);  // criatura mágica, drone, robô, mutante, fera e humanoide
    REQUIRE(d.mobs.areas().size() >= 3);
    for (const MobArea& a : d.mobs.areas()) {
        CHECK(a.max > 0);
        CHECK(a.respawn > 0.0f);
    }
}

TEST_CASE("mobs.json rejeita mob desconhecido em área e tipo inválido") {
    MobDatabase db;
    std::string err;
    Json ruim = Json::parse(R"({"mobs":[{"id":"a","raca":"robo","tipo":"dragao"}]})");
    CHECK_FALSE(db.loadFromJson(ruim, &err));
    CHECK(err.find("dragao") != std::string::npos);
    Json area = Json::parse(R"({"mobs":[{"id":"a","raca":"robo"}],
        "areas":[{"id":"x","distrito":"centro_neon","mobs":[{"id":"b"}]}]})");
    CHECK_FALSE(db.loadFromJson(area, &err));
    CHECK(err.find("b") != std::string::npos);
}

TEST_CASE("nível escala vida e dano do mob") {
    const GameData& d = data();
    const MobDef* fraco = d.mobs.find("drone_vigia");
    const MobDef* forte = d.mobs.find("guardiao_musgo");
    REQUIRE(fraco);
    REQUIRE(forte);
    CHECK(forte->nivel > fraco->nivel);
    CHECK(d.mobs.danoNoNivel(*forte) > forte->dano);
    Cena c;
    const EntityId id = c.mobs.spawnMob(c.world, c.npcs, *forte, {0, 0, 0});
    const Entity* e = c.world.get(id);
    REQUIRE(e);
    CHECK(e->mobId == "guardiao_musgo");
    CHECK(e->progresso.nivel == forte->nivel);
    CHECK(e->stats.vidaMax == doctest::Approx(d.mobs.vidaNoNivel(*forte)));
    CHECK(e->faccaoId == d.mobs.regras().faccao);
    CHECK(e->combate.multDano == doctest::Approx(d.mobs.danoNoNivel(*forte)));
    CHECK_FALSE(e->combate.renasce);
}

TEST_CASE("mob é hostil ao jogador de qualquer raça e não conversa") {
    Cena c;
    const MobDef* m = data().mobs.find("androide_desertor");
    REQUIRE(m);
    // Androide jogador é da mesma raça do mob: mesmo assim é atacado.
    const EntityId p = c.world.spawnCharacter("J", "androide", EntityKind::Player, {0, 0, 0});
    const EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 1.2f});
    CHECK(c.combat.canHarm(c.world, *c.world.get(p), *c.world.get(mob)));
    CHECK(c.combat.canHarm(c.world, *c.world.get(mob), *c.world.get(p)));
    InteractionSystem inter;
    CHECK(inter.findTarget(c.world, c.npcs) == kInvalidEntity);
    // Mob não briga com NPC comum.
    const EntityId npc = c.world.spawnCharacter("N", "humano", EntityKind::Npc, {3, 0, 0});
    CHECK_FALSE(c.combat.canHarm(c.world, *c.world.get(mob), *c.world.get(npc)));
}

TEST_CASE("mob agressivo persegue e ataca; o passivo só revida") {
    Cena c;
    const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
    const MobDef* agressivo = data().mobs.find("mutante_ferrugem");
    const MobDef* passivo = data().mobs.find("robo_carga");
    REQUIRE(agressivo);
    REQUIRE(passivo);
    REQUIRE_FALSE(passivo->agressivo);
    const EntityId a = c.mobs.spawnMob(c.world, c.npcs, *agressivo, {0, 0, 6});
    const EntityId b = c.mobs.spawnMob(c.world, c.npcs, *passivo, {6, 0, 0});
    c.step(0.5f);
    CHECK(c.npcs.find(a)->emCombate);
    CHECK_FALSE(c.npcs.find(b)->emCombate);
    c.step(3.0f);
    CHECK(c.world.get(p)->stats.vida < c.world.get(p)->stats.vidaMax);
    // Apanhou: o passivo entra na briga.
    c.combat.applyDamage(c.world, *c.world.get(b), 1.0f, p);
    c.step(0.1f);
    CHECK(c.npcs.find(b)->emCombate);
}

TEST_CASE("todo item de drops.json existe em itens.json") {
    for (const DropTable& t : data().drops.all()) {
        for (const std::string& item : data().drops.possibleItems(t.id)) {
            INFO("tabela " << t.id << " item " << item);
            CHECK(data().itens.find(item) != nullptr);
        }
    }
}

TEST_CASE("derrotar um mob dá XP ajustado pelo nível e sorteia o saque") {
    Cena c;
    const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
    const MobDef* m = data().mobs.find("guardiao_musgo");
    REQUIRE(m);
    int comSaque = 0;
    for (int i = 0; i < 20; ++i) {
        const EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 30});
        Entity* e = c.world.get(mob);
        c.combat.applyDamage(c.world, *e, e->stats.vida + 1.0f, p);
        for (const CombatEvent& ev : c.combat.takeEvents()) c.mobs.onDeath(c.world, ev);
        const auto rs = c.mobs.takeRewards();
        REQUIRE(rs.size() == 1);
        CHECK(rs[0].mob == "guardiao_musgo");
        // Jogador nível 1 contra mob nível 8: ganha mais que o XP base.
        CHECK(rs[0].xp > m->xp);
        CHECK(rs[0].matador == p);
        for (const DropRoll& s : rs[0].itens) CHECK(s.quantidade >= 1);
        if (!rs[0].itens.empty()) comSaque++;
    }
    CHECK(comSaque >= 15);  // cristal_arcano sai em 85%
    // Mesmo nível: XP base. Jogador muito acima: bem menos.
    c.world.get(p)->progresso.nivel = m->nivel;
    EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 30});
    c.combat.applyDamage(c.world, *c.world.get(mob), 1e6f, p);
    for (const CombatEvent& ev : c.combat.takeEvents()) c.mobs.onDeath(c.world, ev);
    CHECK(c.mobs.takeRewards().at(0).xp == m->xp);
    c.world.get(p)->progresso.nivel = m->nivel + 6;
    mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 30});
    c.combat.applyDamage(c.world, *c.world.get(mob), 1e6f, p);
    for (const CombatEvent& ev : c.combat.takeEvents()) c.mobs.onDeath(c.world, ev);
    CHECK(c.mobs.takeRewards().at(0).xp < m->xp);
}

TEST_CASE("rolagem do saque respeita chance e quantidade") {
    DropDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({"tabelas":[{"id":"t","itens":[
        {"item":"sempre","chance":1.0,"min":2,"max":4},{"item":"nunca","chance":0.0}]}]})")));
    Random r(3);
    for (int i = 0; i < 50; ++i) {
        const auto v = db.roll("t", r);
        REQUIRE(v.size() == 1);
        CHECK(v[0].item == "sempre");
        CHECK(v[0].quantidade >= 2);
        CHECK(v[0].quantidade <= 4);
    }
    CHECK(db.roll("inexistente", r).empty());
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"tabelas":[{"id":"t","itens":[{"item":"x","chance":2}]}]})")));
}

TEST_CASE("spawn enche as áreas até o limite e longe do jogador e da área segura") {
    Cena c;
    const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
    c.mobs.setSafePoint({300, 0, 0});
    c.mobs.populate(c.world, c.npcs);
    const auto& areas = data().mobs.areas();
    int total = 0;
    for (int i = 0; i < static_cast<int>(areas.size()); ++i) {
        if (areas[static_cast<size_t>(i)].mundo != "nexo") {  // [eldoria] outro mundo: nada nasce
            CHECK(c.mobs.countInArea(i) + c.mobs.pendingInArea(i) == 0);
            continue;
        }
        CHECK(c.mobs.countInArea(i) + c.mobs.pendingInArea(i) == areas[static_cast<size_t>(i)].max);
        total += areas[static_cast<size_t>(i)].max;
    }
    CHECK(static_cast<int>(c.mobs.instances().size()) <= total);
    const float distMin = data().mobs.regras().distanciaMinJogador;
    for (const MobInstance& m : c.mobs.instances()) {
        const Entity* e = c.world.get(m.entity);
        REQUIRE(e);
        CHECK(distanceXZ(e->pos, c.world.get(p)->pos) >= distMin);
        CHECK(distanceXZ(e->pos, Vec3{300, 0, 0}) >= distMin);
        // O mob nasce no distrito da área e é um dos mobs dela.
        const MobArea& a = areas[static_cast<size_t>(m.area)];
        bool daArea = false;
        for (const auto& en : a.mobs) daArea = daArea || en.mob == m.mob;
        CHECK(daArea);
        CHECK(data().mobs.find(m.mob)->distrito == a.distrito);
    }
    // Encher de novo não passa do limite.
    c.mobs.populate(c.world, c.npcs);
    for (int i = 0; i < static_cast<int>(areas.size()); ++i) {
        const int esperado = areas[static_cast<size_t>(i)].mundo == "nexo" ? areas[static_cast<size_t>(i)].max : 0;
        CHECK(c.mobs.countInArea(i) + c.mobs.pendingInArea(i) == esperado);
    }
}

TEST_CASE("mob derrotado some depois do tempo de corpo e renasce após o respawn da área") {
    Cena c;
    const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {-5000, 0, 0});
    c.mobs.populate(c.world, c.npcs);
    REQUIRE_FALSE(c.mobs.instances().empty());
    const MobInstance alvo = c.mobs.instances().front();
    const int area = alvo.area;
    const int antes = c.mobs.countInArea(area);
    Entity* e = c.world.get(alvo.entity);
    REQUIRE(e);
    c.combat.applyDamage(c.world, *e, e->stats.vida + 1.0f, p);
    const MobRules& g = data().mobs.regras();
    // Caído: continua no mundo durante o tempo de corpo e não renasce sozinho.
    c.step(g.tempoCorpo * 0.5f);
    REQUIRE(c.world.get(alvo.entity));
    CHECK_FALSE(c.world.get(alvo.entity)->combate.vivo);
    c.step(g.tempoCorpo * 0.5f + 0.2f);
    CHECK(c.world.get(alvo.entity) == nullptr);
    CHECK(c.npcs.find(alvo.entity) == nullptr);
    CHECK(c.mobs.countInArea(area) == antes - 1);
    CHECK(c.mobs.pendingInArea(area) == 1);
    const auto removidos = c.mobs.takeRemoved();
    CHECK(removidos.size() == 1);
    // Depois do respawn da área, a vaga volta com outro mob (outra entidade).
    c.step(data().mobs.areas()[static_cast<size_t>(area)].respawn + 0.5f);
    CHECK(c.mobs.countInArea(area) == antes);
    CHECK(c.mobs.pendingInArea(area) == 0);
    CHECK(c.mobs.find(alvo.entity) == nullptr);
}

TEST_CASE("respawn espera o jogador se afastar do distrito") {
    Cena c;
    MobDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({
        "regras":{"tempo_corpo":0.5,"distancia_min_jogador":1000},
        "mobs":[{"id":"m","raca":"robo","xp":5}],
        "areas":[{"id":"a","distrito":"centro_neon","max":1,"respawn":1,"mobs":[{"id":"m"}]}]})")));
    c.mobs.setData(&db, &data().drops);
    c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
    c.mobs.populate(c.world, c.npcs);
    // Todo ponto do distrito está a menos de 1000 m: nada nasce e a vaga espera.
    CHECK(c.mobs.instances().empty());
    CHECK(c.mobs.pendingInArea(0) == 1);
    c.step(3.0f);
    CHECK(c.mobs.instances().empty());
    // Jogador foi para longe: a vaga é preenchida.
    c.world.player()->pos = {5000, 0, 0};
    c.step(2.5f);
    CHECK(c.mobs.instances().size() == 1);
    CHECK(c.mobs.pendingInArea(0) == 0);
}
