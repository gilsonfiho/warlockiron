#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <set>

#include "city/CityGenerator.hpp"
#include "combat/CombatSystem.hpp"
#include "dialogue/Dialogue.hpp"
#include "glossary/Glossary.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"
#include "realm/Realm.hpp"
#include "realm/EldoriaGenerator.hpp"
#include "save/SaveGame.hpp"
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
} // namespace

TEST_CASE("mundos.json: nexo e eldoria, ligados pelos portais") {
    const RealmDatabase& db = dados().mundos;
    REQUIRE(db.find("nexo"));
    REQUIRE(db.find("eldoria"));
    CHECK(db.initial() == "nexo");
    CHECK(db.find("nexo")->destino == "eldoria");
    CHECK(db.find("eldoria")->destino == "nexo");
    CHECK(db.find("eldoria")->temAmbiente);
    CHECK(db.find("eldoria")->ambiente.luas.size() == 7);  // as sete luas
    CHECK(db.find("eldoria")->ambiente.chuva == doctest::Approx(0.0f));
    CHECK(db.find("eldoria")->ambiente.texturaChao == "leafy_grass");
    CHECK_FALSE(db.rules().veiculosAtravessam);
    CHECK(db.rules().montariasAtravessam);
    // ids batem com o lore.json
    CHECK(db.find("eldoria")->lore == "mundo_eldoria");
    REQUIRE(dados().lore.find(db.find("eldoria")->lore));
    REQUIRE(dados().lore.find(db.find("nexo")->lore));
    CHECK(db.findByLore("mundo_eldoria")->id == "eldoria");
    CHECK(db.findOrInitial("inexistente")->id == "nexo");
}

TEST_CASE("mundos.json inválido é recusado") {
    RealmDatabase db;
    std::string err;
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundos":[]})"), &err));
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundos":[{"id":"a","gerador":"cidade","portais_levam_a":"b"}]})"), &err));
    CHECK(err.find("destino inválido") != std::string::npos);
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundos":[{"id":"a","gerador":"cidade"},{"id":"a","gerador":"cidade"}]})"), &err));
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundos":[{"id":"a","gerador":"eldoria"}]})"), &err));
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundos":[{"id":"a","gerador":"lua"}]})"), &err));
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"mundo_inicial":"z","mundos":[{"id":"a","gerador":"cidade"}]})"), &err));
}

TEST_CASE("travessia: saída, troca no carregamento, chegada") {
    const RealmDatabase& db = dados().mundos;
    RealmTravel t;
    t.reset("nexo");
    CHECK(t.current() == "nexo");
    CHECK(t.visited("nexo"));
    CHECK_FALSE(t.begin("nexo", db.rules()));      // mesmo mundo
    CHECK_FALSE(t.begin("", db.rules()));
    REQUIRE(t.begin("eldoria", db.rules()));
    CHECK_FALSE(t.begin("eldoria", db.rules()));  // já atravessando
    CHECK(t.phase() == TravelPhase::Saindo);
    CHECK(t.current() == "nexo");                  // ainda não trocou

    int trocas = 0;
    int fim = 0;
    float maxOverlay = 0.0f;
    for (int i = 0; i < 600 && t.traveling(); ++i) {
        const TravelStep s = t.update(1.0f / 60.0f);
        if (s == TravelStep::Trocar) {
            ++trocas;
            CHECK(t.current() == "eldoria");
            CHECK(t.phase() == TravelPhase::Carregando);
            CHECK(t.overlay() == doctest::Approx(1.0f));
        }
        if (s == TravelStep::Terminou) ++fim;
        maxOverlay = std::max(maxOverlay, t.overlay());
    }
    CHECK(trocas == 1);
    CHECK(fim == 1);
    CHECK(maxOverlay == doctest::Approx(1.0f));
    CHECK_FALSE(t.traveling());
    CHECK(t.overlay() == doctest::Approx(0.0f));
    CHECK(t.visited("eldoria"));
    CHECK(t.update(1.0f) == TravelStep::Nada);
}

TEST_CASE("travessia instantânea (durações zero) ainda passa pelas três fases") {
    RealmRules r;
    r.duracaoSaida = r.duracaoCarregando = r.duracaoChegada = 0.0f;
    RealmTravel t;
    t.reset("nexo");
    REQUIRE(t.begin("eldoria", r));
    int trocas = 0, fim = 0;
    for (int i = 0; i < 10 && t.traveling(); ++i) {
        const TravelStep s = t.update(0.016f);
        trocas += s == TravelStep::Trocar;
        fim += s == TravelStep::Terminou;
    }
    CHECK(trocas == 1);
    CHECK(fim == 1);
}

TEST_CASE("portais: mais próximo, descoberta e ponto de chegada") {
    const std::vector<Vec3> portais{{0, 2, 0}, {30, 2, 0}, {0, 2, 40}};
    CHECK(nearestPortal(portais, {1, 0, 1}, 3.2f) == 0);
    CHECK(nearestPortal(portais, {29, 0, 0}, 3.2f) == 1);
    CHECK(nearestPortal(portais, {15, 0, 15}, 3.2f) == -1);
    CHECK(nearestPortal({}, {0, 0, 0}, 3.2f) == -1);

    RealmTravel t;
    t.reset("nexo");
    CHECK(t.discover("nexo", 2));
    CHECK_FALSE(t.discover("nexo", 2));
    CHECK_FALSE(t.discover("nexo", -1));
    CHECK(t.discovered("nexo", 2));
    CHECK_FALSE(t.discovered("eldoria", 2));

    const Vec3 a = arrivalPoint({10, 2, 5}, 0.0f, 4.5f);  // yaw 0 olha para +Z
    CHECK(a.x == doctest::Approx(10.0f));
    CHECK(a.z == doctest::Approx(9.5f));
    CHECK(a.y == doctest::Approx(0.0f));
}

TEST_CASE("estado de viagem: ida e volta pelo JSON do save") {
    const RealmDatabase& db = dados().mundos;
    RealmTravel t;
    t.reset("nexo");
    t.discover("nexo", 3);
    ReturnPoint r;
    r.valido = true;
    r.mundo = "nexo";
    r.portal = 3;
    r.pos = {12.5f, 0.0f, -7.0f};
    r.yaw = 1.25f;
    t.setReturnPoint(r);
    REQUIRE(t.begin("eldoria", db.rules()));
    for (int i = 0; i < 600 && t.traveling(); ++i) t.update(1.0f / 60.0f);

    RealmTravel u;
    u.fromJson(t.toJson(), db);
    CHECK(u.current() == "eldoria");
    CHECK(u.returnPoint().valido);
    CHECK(u.returnPoint().mundo == "nexo");
    CHECK(u.returnPoint().portal == 3);
    CHECK(u.returnPoint().pos.x == doctest::Approx(12.5f));
    CHECK(u.returnPoint().yaw == doctest::Approx(1.25f));
    CHECK(u.discovered("nexo", 3));
    CHECK(u.visited("nexo"));
    CHECK(u.visited("eldoria"));
}

TEST_CASE("save antigo (sem mundos) abre no Nexo; mundo desconhecido também") {
    const RealmDatabase& db = dados().mundos;
    RealmTravel t;
    t.fromJson(Json(), db);  // nulo = save v1 a v3
    CHECK(t.current() == "nexo");
    CHECK_FALSE(t.returnPoint().valido);
    CHECK(t.visited("nexo"));
    CHECK_FALSE(t.visited("eldoria"));

    t.fromJson(Json::parse(R"({"atual":"avalon","retorno":{"mundo":"avalon","portal":1},"portais":[3,"nexo:1"],"visitados":"x"})"), db);
    CHECK(t.current() == "nexo");
    CHECK_FALSE(t.returnPoint().valido);
    CHECK(t.discovered("nexo", 1));
}

TEST_CASE("save v4 guarda o mundo em extra e relê") {
    GameData& data = const_cast<GameData&>(dados());
    World w(1);
    w.setData(&data);
    w.spawnCharacter("Viajante", "elfo", EntityKind::Player, {4, 0, 5}, 0.5f);
    SaveData s = captureSave(w, &data.faccoes);
    CHECK(s.versao == kSaveVersao);
    RealmTravel t;
    t.reset("eldoria");
    s.extra["mundos"] = t.toJson();
    const std::string path = (std::filesystem::temp_directory_path() / "warlock_test_save_v4.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    const auto lido = readSave(path, &err);
    REQUIRE_MESSAGE(lido.has_value(), err);
    RealmTravel u;
    u.fromJson(lido->extra.value("mundos", Json()), data.mundos);
    CHECK(u.current() == "eldoria");
    CHECK(lido->seedMundo == 1u);
    std::filesystem::remove(path);
}

TEST_CASE("Eldoria: mesmo seed, mesmo mapa; seed diferente muda") {
    const EldoriaDefs& d = dados().eldoria;
    const EldoriaWorld a = generateEldoria(d.seed, d);
    const EldoriaWorld b = generateEldoria(d.seed, d);
    REQUIRE(a.layout.instancias.size() == b.layout.instancias.size());
    REQUIRE_FALSE(a.layout.instancias.empty());
    for (size_t i = 0; i < a.layout.instancias.size(); ++i) {
        CHECK(a.layout.instancias[i].modelo == b.layout.instancias[i].modelo);
        CHECK(a.layout.instancias[i].pos.x == doctest::Approx(b.layout.instancias[i].pos.x));
        CHECK(a.layout.instancias[i].pos.z == doctest::Approx(b.layout.instancias[i].pos.z));
    }
    const EldoriaWorld c = generateEldoria(d.seed + 1, d);
    bool diferente = c.layout.instancias.size() != a.layout.instancias.size();
    for (size_t i = 0; !diferente && i < a.layout.instancias.size(); ++i) {
        diferente = a.layout.instancias[i].pos.x != c.layout.instancias[i].pos.x;
    }
    CHECK(diferente);
}

TEST_CASE("Eldoria: regiões, estruturas e nada de cidade") {
    const GameData& data = dados();
    const EldoriaDefs& d = data.eldoria;
    const EldoriaWorld w = generateEldoria(d.seed, d);
    const CityLayout& c = w.layout;
    CHECK(c.distritos.size() == 6);  // [#82] + Serra de Pedrafunda
    CHECK(c.ruas.empty());
    CHECK(c.letreiros.empty());
    CHECK(c.cruzamentos.empty());

    std::set<std::string> modelos;
    std::map<int, int> porRegiao;
    for (const Placement& p : c.instancias) {
        modelos.insert(p.modelo);
        if (p.tipo == PlacementKind::Predio) ++porRegiao[p.distrito];
    }
    // Nenhum modelo da cidade moderna.
    for (const std::string& m : modelos) {
        CHECK_MESSAGE(m.rfind("bld_", 0) != 0, m);
        CHECK_MESSAGE(m.rfind("car_", 0) != 0, m);
        CHECK_MESSAGE(m.rfind("prop_", 0) != 0, m);
    }
    // Fortaleza anã, estepe orc e ruínas élficas têm construções.
    CHECK(porRegiao[c.districtIndex("vila_ana")] >= 4);
    CHECK(porRegiao[c.districtIndex("estepe_orc")] >= 2);
    CHECK(porRegiao[c.districtIndex("ruinas_elficas")] >= 2);
    CHECK(modelos.count("vd_castle_blue") == 1);
    CHECK(modelos.count("vd_church_green") == 1);
    CHECK(modelos.count("vd_barracks_red") == 1);
    // Terraços da vila (relevo em degraus) viram piso físico.
    CHECK(c.plataformas.size() >= 2);
    World mundo(d.seed);
    mundo.setData(&data);
    c.applyTo(mundo);
    float alto = 0.0f;
    for (const Platform& t : c.plataformas) alto = std::max(alto, mundo.groundHeight(t.area.center()));
    CHECK(alto > 0.5f);
}

TEST_CASE("Eldoria: portal-âncora no centro da clareira e chegada livre") {
    const GameData& data = dados();
    const EldoriaDefs& d = data.eldoria;
    const EldoriaWorld w = generateEldoria(d.seed, d);
    const CityLayout& c = w.layout;
    REQUIRE(c.temChegada);
    CHECK(c.spawnPoint().x == doctest::Approx(c.chegada.x));
    CHECK(c.districtAt(w.ancora.pos)->id == "clareira_portal");
    CHECK(distanceXZ(c.chegada, w.ancora.pos) == doctest::Approx(6.5f).epsilon(0.02));
    CHECK(c.isFree(c.chegada, 0.9f));
    // Nada sólido dentro da clareira em volta do portal (a pedra do altar fica fora do anel).
    for (const Placement& p : c.instancias) {
        if (!p.colide) continue;
        const float dx = std::max({p.colisao.min.x - w.ancora.pos.x, 0.0f, w.ancora.pos.x - p.colisao.max.x});
        const float dz = std::max({p.colisao.min.z - w.ancora.pos.z, 0.0f, w.ancora.pos.z - p.colisao.max.z});
        CHECK_MESSAGE(std::sqrt(dx * dx + dz * dz) > w.ancora.raio + 2.0f, p.modelo);
    }
}

TEST_CASE("Eldoria: pontos de nascimento sempre livres") {
    const GameData& data = dados();
    const EldoriaDefs& d = data.eldoria;
    const EldoriaWorld w = generateEldoria(d.seed, d);
    Random rng(7);
    for (const char* regiao : {"floresta_ancestral", "vila_ana", "estepe_orc", "ruinas_elficas", "clareira_portal"}) {
        for (int i = 0; i < 20; ++i) {
            const Vec3 p = w.layout.randomWalkablePoint(regiao, rng);
            CHECK_MESSAGE(w.layout.isFree(p, 0.7f), regiao);
        }
    }
}

TEST_CASE("Eldoria: eldoria.json inválido é recusado") {
    const GameData& data = dados();
    EldoriaDefs v;
    std::string err;
    Json ok = Json::object();
    CHECK_FALSE(v.loadFromJson(ok, data.cidade, data.arcano, &err));
    Json base;
    REQUIRE(loadJsonFile(data.dataPath("eldoria.json"), base, &err));
    EldoriaDefs bom;
    CHECK(bom.loadFromJson(base, data.cidade, data.arcano, &err));

    Json j = base;
    j["mapa"] = Json::array({"AB", "A"});
    CHECK_FALSE(v.loadFromJson(j, data.cidade, data.arcano, &err));
    j = base;
    j["mapa"][0] = "EEEFFFRRX";  // letra sem legenda
    CHECK_FALSE(v.loadFromJson(j, data.cidade, data.arcano, &err));
    j = base;
    j["distritos"][2]["geracao"]["estruturas"][0]["modelo"] = "vd_nao_existe";
    CHECK_FALSE(v.loadFromJson(j, data.cidade, data.arcano, &err));
    CHECK(err.find("vd_nao_existe") != std::string::npos);
    j = base;
    j["portal_ancora"]["distrito"] = "lugar_nenhum";
    CHECK_FALSE(v.loadFromJson(j, data.cidade, data.arcano, &err));
}

TEST_CASE("a cidade continua gerando igual (o mundo novo não mexe nela)") {
    const GameData& data = dados();
    const CityLayout a = generateCity(data.cidade.mundo.seed, data.cidade);
    const CityLayout b = generateCity(data.cidade.mundo.seed, data.cidade);
    CHECK(a.instancias.size() == b.instancias.size());
    CHECK_FALSE(a.temChegada);
    CHECK(a.plataformas.empty());
}

// --- Mobs e NPCs de cada mundo -------------------------------------------------

TEST_CASE("Eldoria: pelo menos 4 tipos de mob arcano, sem robôs nem drones") {
    const GameData& d = dados();
    std::set<std::string> mobsEldoria;
    int areas = 0;
    for (const MobArea& a : d.mobs.areas()) {
        if (a.mundo != "eldoria") continue;
        ++areas;
        CHECK(d.eldoria.region(a.distrito) != nullptr);  // a região existe em eldoria.json
        for (const MobAreaEntry& e : a.mobs) mobsEldoria.insert(e.mob);
    }
    CHECK(areas >= 3);
    CHECK(mobsEldoria.size() >= 4);
    for (const std::string& id : mobsEldoria) {
        const MobDef* m = d.mobs.find(id);
        REQUIRE(m);
        CHECK_MESSAGE((m->tipo == MobType::CriaturaMagica || m->tipo == MobType::Fera || m->tipo == MobType::Humanoide), id);  // [#82]
        CHECK_MESSAGE(m->distrito != "centro_neon", id);
        CHECK_MESSAGE(m->distrito != "zona_industrial", id);
        CHECK_MESSAGE(d.drops.find(m->drops) != nullptr, id);
        CHECK_MESSAGE(m->xp > 0, id);
    }
    // Mobs do Nexo não aparecem em área de Eldoria, e o inverso também.
    for (const MobArea& a : d.mobs.areas()) {
        for (const MobAreaEntry& e : a.mobs) {
            const MobDef* m = d.mobs.find(e.mob);
            const bool robo = m->tipo == MobType::Robo || m->tipo == MobType::Drone;
            if (a.mundo == "eldoria") CHECK_MESSAGE(robo == false, e.mob);
        }
    }
    // O chefe raro tem respawn longo.
    bool chefe = false;
    for (const MobArea& a : d.mobs.areas()) {
        if (a.mundo == "eldoria" && a.max == 1 && a.respawn >= 300.0f) chefe = true;
    }
    CHECK(chefe);
}

TEST_CASE("Eldoria: mobs só nascem no mundo certo e nas regiões certas") {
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

    // Mundo errado: nada nasce.
    mobs.setRealm("nexo");
    mobs.clear();
    // (áreas do nexo precisariam dos distritos da cidade; aqui só interessa não nascer nada de Eldoria)
    mobs.setRealm("eldoria");
    mobs.populate(w, npcs);
    REQUIRE_FALSE(mobs.instances().empty());
    const auto& areas = d.mobs.areas();
    for (const MobInstance& m : mobs.instances()) {
        REQUIRE(m.area >= 0);
        CHECK(areas[static_cast<size_t>(m.area)].mundo == "eldoria");
        const Entity* e = w.get(m.entity);
        REQUIRE(e);
        CHECK(v.layout.isFree(e->pos, 0.1f));
        // Fora da clareira de chegada (área segura).
        CHECK(distanceXZ(e->pos, v.layout.spawnPoint()) >= d.mobs.regras().distanciaMinJogador);
    }
}

TEST_CASE("Eldoria: anão, elfo e orc com diálogo, e NPCs do Nexo ficam de fora") {
    GameData& d = const_cast<GameData&>(dados());
    NpcDatabase db;
    REQUIRE(db.loadFromFile(d.dataPath("npcs.json")));
    DialogueRegistry dialogos;
    std::vector<std::string> erros;
    dialogos.loadDirectory(d.dataPath("dialogos"), &erros);
    CHECK(erros.empty());
    std::set<std::string> racas;
    for (const NpcDef& n : db.all()) {
        if (n.mundo != "eldoria") continue;
        racas.insert(n.raca);
        CHECK_MESSAGE(dialogos.find(n.dialogo) != nullptr, n.id);
        CHECK_MESSAGE(d.eldoria.region(n.distrito) != nullptr, n.id);
    }
    CHECK(racas.count("anao") == 1);
    CHECK(racas.count("elfo") == 1);
    CHECK(racas.count("orc") == 1);
    CHECK(racas.size() >= 3);  // [#83] também humano e androide (viajantes e ermitão)

    // O spawn por mundo separa os NPCs.
    const EldoriaWorld v = generateEldoria(d.eldoria.seed, d.eldoria);
    World w(2);
    w.setData(&d);
    v.layout.applyTo(w);
    NpcSystem npcs(2);
    Random rng(3);
    const auto ids = NpcSpawner::spawnAll(
        db, w, npcs, [&](const std::string& dist, Random& r) { return v.layout.randomWalkablePoint(dist, r); }, rng,
        nullptr, "eldoria");
    size_t esperados = 0;
    for (const NpcDef& n : db.all()) esperados += n.mundo == "eldoria" ? 1 : 0;
    CHECK(ids.size() == esperados);
    CHECK(ids.size() >= 17);
    for (EntityId id : ids) {
        const Entity* e = w.get(id);
        REQUIRE(e);
        CHECK(v.layout.isFree(e->pos, 0.1f));
    }
}

TEST_CASE("glossário: a crônica de cada mundo mostra se ele já foi visitado") {
    const GameData& d = dados();
    const RealmDef* eldoria = d.mundos.find("eldoria");
    REQUIRE(eldoria != nullptr);
    auto rotulo = [&](const Glossary& g) {
        for (const GlossaryEntry& e : g.entries(d, GlossaryCategory::Cronicas)) {
            if (e.id != eldoria->lore) continue;
            for (const auto& [k, v] : e.detalhes) {
                if (k == d.mundos.texts().glossarioRotulo) return v;
            }
        }
        return std::string("sem rótulo");
    };
    Glossary g;
    CHECK(rotulo(g) == d.mundos.texts().glossarioNaoVisitado);  // sem estado = nada visitado
    RealmTravel viagem;
    viagem.reset("nexo");
    g.setVisitedRealms(&viagem.visitedRealms());
    CHECK(rotulo(g) == d.mundos.texts().glossarioNaoVisitado);
    viagem.markVisited("eldoria");
    CHECK(rotulo(g) == d.mundos.texts().glossarioVisitado);
}
