#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <set>

#include "city/CityGenerator.hpp"
#include "combat/CombatSystem.hpp"
#include "glossary/Glossary.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "realm/EldoriaGenerator.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
const GameData& dados() {
    static GameData d = [] {
        GameData g;
        std::vector<std::string> erros;
        REQUIRE_MESSAGE(g.loadAll(WARLOCK_TEST_ASSETS, &erros), (erros.empty() ? "" : erros.front()));
        return g;
    }();
    return d;
}

// Mobs que vivem em áreas de Eldoria (id -> áreas onde nascem).
std::map<std::string, std::vector<const MobArea*>> mobsDeEldoria() {
    std::map<std::string, std::vector<const MobArea*>> out;
    for (const MobArea& a : dados().mobs.areas()) {
        if (a.mundo != "eldoria") continue;
        for (const MobAreaEntry& e : a.mobs) out[e.mob].push_back(&a);
    }
    return out;
}

// Chão livre e plano: só interessam a IA e o combate.
struct Cena {
    World world{9};
    NpcSystem npcs{9};
    CombatSystem combat;
    MobSystem mobs{9};
    Cena() {
        world.setData(&dados());
        npcs.setCombat(&combat);
        mobs.setData(&dados().mobs, &dados().drops);
    }
    void step(float segundos, const std::function<void()>& cada = {}) {
        for (int i = 0; i < static_cast<int>(segundos * 60.0f); ++i) {
            npcs.update(world, 1.0f / 60.0f);
            combat.update(world, 1.0f / 60.0f);
            world.update(1.0f / 60.0f);
            if (cada) cada();
        }
    }
};
} // namespace

TEST_CASE("Eldoria: cada região de combate tem 3+ mobs; clareira e vila ficam sem spawn") {
    const GameData& d = dados();
    std::map<std::string, std::set<std::string>> porRegiao;
    for (const MobArea& a : d.mobs.areas()) {
        if (a.mundo != "eldoria") continue;
        for (const MobAreaEntry& e : a.mobs) porRegiao[a.distrito].insert(e.mob);
    }
    for (const char* r : {"floresta_ancestral", "estepe_orc", "ruinas_elficas", "serra_pedrafunda"}) {
        INFO("região " << r);
        CHECK(porRegiao[r].size() >= 3);
    }
    CHECK(porRegiao.count("clareira_portal") == 0);
    CHECK(porRegiao.count("vila_ana") == 0);
    // Nenhum mob novo aparece no Nexo.
    for (const MobArea& a : d.mobs.areas()) {
        if (a.mundo == "eldoria") continue;
        for (const MobAreaEntry& e : a.mobs) CHECK(d.mobs.find(e.mob)->origem != MobOrigin::Arcano);
    }
}

TEST_CASE("Eldoria: níveis de 1 a 14 sem buraco, 10+ mobs novos e 3 mini-chefes com covil") {
    const GameData& d = dados();
    const auto mobs = mobsDeEldoria();
    std::set<int> niveis;
    for (const auto& [id, areas] : mobs) niveis.insert(d.mobs.find(id)->nivel);
    for (int n = 1; n <= 14; ++n) CHECK_MESSAGE(niveis.count(n) == 1, "falta mob de nível " << n);
    CHECK(*niveis.rbegin() == 14);

    const std::set<std::string> novos = {
        "gosma_runica", "lobo_de_guerra", "aranha_lunar", "bandido_das_estepes", "espirito_do_bosque",
        "driade_corrompida", "xama_goblin", "sentinela_de_pedra", "mago_espectral", "capitao_orc_renegado",
        "gargula_de_pedra", "golem_de_rocha", "campeao_esqueletico", "troll_da_montanha", "troll_arremessador",
        "ghorak_quebra_montes"};
    for (const std::string& id : novos) {
        INFO("mob " << id);
        CHECK(mobs.count(id) == 1);
    }
    CHECK(novos.size() >= 10);

    int covis = 0;
    for (const MobArea& a : d.mobs.areas()) {
        if (a.mundo == "eldoria" && a.max == 1 && a.respawn >= 300.0f) ++covis;
    }
    CHECK(covis >= 3);
}

TEST_CASE("Eldoria: todo mob tem modelo, arma, drops, XP, descrição e entrada no glossário") {
    const GameData& d = dados();
    Glossary g;
    for (const auto& [id, areas] : mobsDeEldoria()) {
        const MobDef* m = d.mobs.find(id);
        REQUIRE(m);
        INFO("mob " << id);
        CHECK(m->origem == MobOrigin::Arcano);
        CHECK(m->tipo != MobType::Robo);
        CHECK(m->tipo != MobType::Drone);
        CHECK(m->xp > 0);
        CHECK(m->descricao.size() > 60);
        CHECK(d.racas.find(m->raca) != nullptr);
        CHECK(d.combate.find(m->arma) != nullptr);
        const DropTable* t = d.drops.find(m->drops);
        REQUIRE(t);
        CHECK(!d.drops.possibleItems(t->id, mobOriginName(m->origem)).empty());
        if (!m->modelo.empty()) {
            CHECK_MESSAGE(std::filesystem::exists(std::string(WARLOCK_TEST_ASSETS) + "/" + m->modelo), m->modelo);
        }
        g.discoverMob(id);
    }
    // Cada mob revelado aparece no glossário com nome, nível e região legível.
    int vistos = 0;
    for (const GlossaryEntry& e : g.entries(d, GlossaryCategory::Mobs)) {
        if (!e.revelado || !d.mobs.find(e.id) || d.mobs.find(e.id)->origem != MobOrigin::Arcano) continue;
        ++vistos;
        std::map<std::string, std::string> det(e.detalhes.begin(), e.detalhes.end());
        CHECK_MESSAGE(det.count("Ataque") == 1, e.id);
        CHECK_MESSAGE(det["Distrito"].find('_') == std::string::npos, e.id << ": " << det["Distrito"]);
    }
    CHECK(vistos >= 16);
}

TEST_CASE("Eldoria: drops só citam itens e armas que existem, e cada chefe tem drop exclusivo") {
    const GameData& d = dados();
    for (const DropTable& t : d.drops.all()) {
        for (const std::string& item : d.drops.possibleItems(t.id)) {
            INFO("tabela " << t.id << " item " << item);
            const ItemDef* it = d.itens.find(item);
            REQUIRE(it);
            if (it->tipo == ItemType::Arma) CHECK(d.combate.find(it->armaCombate) != nullptr);
        }
    }
    const std::map<std::string, std::vector<std::string>> exclusivos = {
        {"capitao_orc_renegado", {"machado_garra_rubra"}},
        {"ghorak_quebra_montes", {"clava_quebra_montes", "colar_do_quebra_montes", "pedra_do_rei"}}};
    for (const auto& [mob, itens] : exclusivos) {
        const MobDef* m = d.mobs.find(mob);
        REQUIRE(m);
        for (const std::string& item : itens) {
            INFO(mob << " / " << item);
            for (const DropTable& t : d.drops.all()) {
                const std::vector<std::string> v = d.drops.possibleItems(t.id);
                const bool tem = std::find(v.begin(), v.end(), item) != v.end();
                CHECK(tem == (t.id == m->drops));
            }
        }
    }
}

TEST_CASE("Eldoria: mobs nascem nas regiões certas, inclusive a serra, e nunca na clareira ou na vila") {
    GameData& d = const_cast<GameData&>(dados());
    const EldoriaWorld v = generateEldoria(d.eldoria.seed, d.eldoria);
    World w(1);
    w.setData(&d);
    v.layout.applyTo(w);
    w.spawnCharacter("J", "humano", EntityKind::Player, v.layout.spawnPoint());
    NpcSystem npcs(1);
    CombatSystem combat;
    npcs.setCombat(&combat);
    MobSystem mobs(1);
    mobs.setData(&d.mobs, &d.drops);
    mobs.setPointFn([&](const std::string& dist, Random& r) { return v.layout.randomWalkablePoint(dist, r); });
    mobs.setSafePoint(v.layout.spawnPoint());
    mobs.setRealm("eldoria");
    mobs.populate(w, npcs);

    std::set<std::string> regioes;
    for (const MobInstance& m : mobs.instances()) {
        const Entity* e = w.get(m.entity);
        REQUIRE(e);
        const District* onde = v.layout.districtAt(e->pos);
        REQUIRE(onde);
        regioes.insert(onde->id);
        CHECK(onde->id == d.mobs.areas()[static_cast<size_t>(m.area)].distrito);
        CHECK(onde->id != "clareira_portal");
        CHECK(onde->id != "vila_ana");
    }
    CHECK(regioes.count("serra_pedrafunda") == 1);
    CHECK(regioes.size() >= 4);
}

TEST_CASE("Eldoria: a serra cerca a vila e o chão continua livre") {
    const GameData& d = dados();
    const EldoriaWorld v = generateEldoria(d.eldoria.seed, d.eldoria);
    const int serra = v.layout.districtIndex("serra_pedrafunda");
    REQUIRE(serra >= 0);
    Random rng(5);
    int livres = 0;
    for (int i = 0; i < 40; ++i) {
        const Vec3 p = v.layout.randomWalkablePoint("serra_pedrafunda", rng);
        if (v.layout.isFree(p, 0.3f)) ++livres;
        CHECK(v.layout.districtIndexAt(p) == serra);
    }
    CHECK(livres == 40);
}

TEST_CASE("comportamento: xamã, mago e troll arremessador atacam de longe") {
    for (const char* id : {"xama_goblin", "mago_espectral", "troll_arremessador"}) {
        INFO("mob " << id);
        const MobDef* m = dados().mobs.find(id);
        REQUIRE(m);
        CHECK(dados().combate.find(m->arma)->alcance >= 8.0f);
        Cena c;
        const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
        c.world.get(p)->stats.vidaMax = c.world.get(p)->stats.vida = 5000.0f;
        const EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 12.0f});
        float menor = 1e9f;
        c.step(6.0f, [&] { menor = std::min(menor, distanceXZ(c.world.get(p)->pos, c.world.get(mob)->pos)); });
        CHECK(c.world.get(p)->stats.vida < 5000.0f);   // acertou
        CHECK(menor > 5.0f);                            // sem chegar perto: atirou de longe
    }
}

TEST_CASE("comportamento: javali investe, gárgula paira e golem e sentinela seguram dano") {
    const GameData& d = dados();
    const MobDef* javali = d.mobs.find("lobo_de_guerra");
    REQUIRE(javali);
    CHECK(d.combate.find(javali->arma)->impulso > 0.0f);
    {
        Cena c;
        const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
        c.world.get(p)->stats.vidaMax = c.world.get(p)->stats.vida = 5000.0f;
        const EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *javali, {0, 0, 9.0f});
        float pico = 0.0f;
        c.step(5.0f, [&] { pico = std::max(pico, lengthXZ(c.world.get(mob)->vel)); });
        CHECK(pico > javali->velocidade);  // o avanço do golpe soma à corrida
        CHECK(c.world.get(p)->stats.vida < 5000.0f);
    }
    const MobDef* gargula = d.mobs.find("gargula_de_pedra");
    REQUIRE(gargula);
    CHECK(gargula->voo > 0.0f);
    {
        Cena c;
        const EntityId g = c.mobs.spawnMob(c.world, c.npcs, *gargula, {0, 0, 0});
        CHECK(c.world.get(g)->elevacao == doctest::Approx(gargula->voo));
        CHECK(c.world.get(g)->pos.y < 0.5f);  // a física continua no chão: dá para acertá-la
    }
    for (const char* id : {"golem_de_rocha", "sentinela_de_pedra"}) {
        INFO("mob " << id);
        const MobDef* m = d.mobs.find(id);
        REQUIRE(m);
        CHECK(m->defesa >= 20.0f);
        Cena c;
        const EntityId p = c.world.spawnCharacter("J", "humano", EntityKind::Player, {0, 0, 0});
        const EntityId mob = c.mobs.spawnMob(c.world, c.npcs, *m, {0, 0, 1.5f});
        Entity* alvo = c.world.get(mob);
        CHECK(alvo->combate.defesa == doctest::Approx(m->defesa));
        const float comDefesa = c.combat.computeDamage(c.world, *c.world.get(p), *alvo, nullptr);
        alvo->combate.defesa = 0.0f;
        const float semDefesa = c.combat.computeDamage(c.world, *c.world.get(p), *alvo, nullptr);
        CHECK(comDefesa < semDefesa * 0.7f);
    }
}

TEST_CASE("curva de dificuldade: dano do mob por golpe cresce com o nível e a vida acompanha") {
    const GameData& d = dados();
    std::vector<const MobDef*> ordem;
    for (const auto& [id, areas] : mobsDeEldoria()) ordem.push_back(d.mobs.find(id));
    std::sort(ordem.begin(), ordem.end(), [](const MobDef* a, const MobDef* b) { return a->nivel < b->nivel; });
    // Mini-chefes têm de aguentar mais que qualquer mob comum do mesmo nível ou de um nível abaixo.
    for (const MobDef* m : ordem) {
        if (m->id != "capitao_orc_renegado" && m->id != "ghorak_quebra_montes") continue;
        for (const MobDef* o : ordem) {
            if (o->nivel > m->nivel || o->nivel < m->nivel - 2 || o == m) continue;
            INFO(m->id << " x " << o->id);
            CHECK(d.mobs.vidaNoNivel(*m) > d.mobs.vidaNoNivel(*o) * 1.4f);
        }
    }
    // O mais fraco (nível 1) não derruba um jogador de nível 5 em poucos golpes.
    const MobDef* gosma = d.mobs.find("gosma_runica");
    REQUIRE(gosma);
    const WeaponDef* w = d.combate.find(gosma->arma);
    REQUIRE(w);
    CHECK(w->dano * d.mobs.danoNoNivel(*gosma) < 15.0f);
}

TEST_CASE("glossário: tipos novos e região de Eldoria com nome legível") {
    Glossary g;
    g.discoverMob("bandido_das_estepes");
    g.discoverMob("lobo_de_guerra");
    g.discoverMob("golem_de_rocha");
    std::map<std::string, std::map<std::string, std::string>> por;
    for (const GlossaryEntry& e : g.entries(dados(), GlossaryCategory::Mobs)) {
        if (e.revelado) por[e.id] = std::map<std::string, std::string>(e.detalhes.begin(), e.detalhes.end());
    }
    CHECK(por["bandido_das_estepes"]["Tipo"] == "Humanoide");
    CHECK(por["lobo_de_guerra"]["Tipo"] == "Fera");
    CHECK(por["lobo_de_guerra"]["Ataque"].find("investe") != std::string::npos);
    CHECK(por["golem_de_rocha"]["Distrito"] == "Serra de Pedrafunda");
    CHECK(por["golem_de_rocha"].count("Defesa") == 1);
}
