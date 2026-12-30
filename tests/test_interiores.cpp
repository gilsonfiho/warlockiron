// [interiores] #180: portas na cidade, salas em que dá para andar, NPC atrás do balcão e save lá dentro.
#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <queue>
#include <set>
#include <vector>

#include "arcano/ArcanoLayout.hpp"
#include "city/CityGenerator.hpp"
#include "core/Utf8.hpp"
#include "interior/Interior.hpp"
#include "item/Shop.hpp"
#include "npc/NpcSystem.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

struct Cena {
    CityLayout cidade;
    std::vector<InteriorAvoid> evitar;
    std::vector<InteriorSite> predios;
};

// O mesmo que Game::placeBuildings faz no Nexo.
Cena montar(uint64_t seed) {
    const GameData& d = dados();
    Cena c;
    c.cidade = generateCity(seed, d.cidade);
    ArcanoDefs arcano;
    REQUIRE(arcano.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/arcano.json"));
    for (const Portal& p : generateArcano(c.cidade, arcano, seed).portais) c.evitar.push_back({p.pos, 5.0f});
    const ShopSpots loja = placeShop(c.cidade);
    c.evitar.push_back({loja.vendedor, 3.0f});
    c.evitar.push_back({loja.bau, 3.5f});
    c.predios = placeInteriors(d.interiores, "nexo", c.cidade, d.cidade, c.evitar);
    return c;
}

void popular(World& w, const Cena& c) {
    c.cidade.applyTo(w);
    for (const InteriorSite& s : c.predios) {
        for (const AABB& a : interiorColliders(s, dados().cidade)) w.addCollider(a);
        w.addRoom(s.sala());
    }
}

EntityId jogador(World& w, const Vec3& pos) {
    Entity e;
    e.kind = EntityKind::Player;
    e.pos = pos;
    const EntityId id = w.spawn(e);
    w.setPlayerId(id);
    return id;
}

void andar(World& w, EntityId id, const Vec3& dir, float segundos) {
    MoveInput in;
    in.direcao = dir;
    in.correr = true;
    for (int i = 0; i < static_cast<int>(segundos * 60.0f); ++i) {
        w.setInput(id, in);
        w.update(1.0f / 60.0f);
    }
}

bool livre(const std::vector<AABB>& cols, const Vec3& p, float raio) {
    return std::none_of(cols.begin(), cols.end(), [&](const AABB& c) {
        return c.min.y < 1.7f && c.max.y > 0.05f && p.x > c.min.x - raio && p.x < c.max.x + raio && p.z > c.min.z - raio &&
               p.z < c.max.z + raio;
    });
}

// Preenche a sala a partir da entrada, em passos de 25 cm, com folga para o corpo.
std::set<std::pair<int, int>> alcancaveis(const InteriorSite& s) {
    const std::vector<AABB> cols = interiorColliders(s, dados().cidade);
    std::set<std::pair<int, int>> vistos{{0, 0}};
    std::queue<std::pair<int, int>> fila;
    fila.push({0, 0});
    while (!fila.empty()) {
        const auto [x, z] = fila.front();
        fila.pop();
        for (const auto& [dx, dz] : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const std::pair<int, int> n{x + dx, z + dz};
            const Vec3 p = s.entrada() + Vec3{n.first * 0.25f, 0.0f, n.second * 0.25f};
            if (vistos.count(n) || !s.sala().containsXZ(p) || !livre(cols, p, 0.4f)) continue;
            vistos.insert(n);
            fila.push(n);
        }
    }
    return vistos;
}

bool chega(const InteriorSite& s, const std::set<std::pair<int, int>>& chao, const Vec3& alvo, float perto) {
    return std::any_of(chao.begin(), chao.end(), [&](const auto& n) {
        return distanceXZ(s.entrada() + Vec3{n.first * 0.25f, 0.0f, n.second * 0.25f}, alvo) <= perto;
    });
}
} // namespace

TEST_CASE("interiores: shopping e ferraria têm os balcões que as próximas issues usam") {
    const GameData& d = dados();
    const InteriorDef* shopping = d.interiores.find("shopping");
    const InteriorDef* ferraria = d.interiores.find("ferraria");
    REQUIRE(shopping);
    REQUIRE(ferraria);
    std::set<std::string> ids;
    for (const InteriorCounter& b : shopping->balcoes) ids.insert(b.id);
    CHECK(ids == std::set<std::string>{"armas", "compra_venda", "trocas"});
    REQUIRE(ferraria->balcoes.size() == 1);
    CHECK(ferraria->balcoes[0].id == "forja");
    for (const InteriorDef& def : d.interiores.all()) {
        CAPTURE(def.id);
        CHECK_FALSE(def.promptEntrar.empty());
        for (const InteriorProp& m : def.moveis) {
            const ModelDef* mod = d.cidade.findModel(m.modelo);
            REQUIRE(mod);
            CHECK(std::filesystem::exists(std::string(WARLOCK_TEST_ASSETS) + "/models/" + mod->arquivo));
        }
    }
}

TEST_CASE("interiores: dados inválidos são recusados") {
    InteriorDatabase db;
    std::string err;
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"interiores":[{"nome":"sem id"}]})"), dados().cidade, &err));
    CHECK_FALSE(err.empty());
    CHECK_FALSE(db.loadFromJson(
        Json::parse(R"({"interiores":[{"id":"x","fachada":{"modelos":["bld_downtown_large"]},"moveis":[{"modelo":"nao_existe"}]}]})"),
        dados().cidade, &err));
}

TEST_CASE("interiores: toda cidade tem as duas portas, livres e em prédios diferentes") {
    for (uint64_t seed : std::initializer_list<uint64_t>{dados().cidade.mundo.seed, 1, 7, 42, 999, 20270101}) {
        CAPTURE(seed);
        const Cena c = montar(seed);
        REQUIRE(c.predios.size() == dados().interiores.all().size());
        CHECK(c.predios[0].predio != c.predios[1].predio);
        for (const InteriorSite& s : c.predios) {
            CAPTURE(s.def->id);
            CHECK(c.cidade.isFree(s.degrau, 0.6f));
            CHECK(c.cidade.bounds().containsXZ(s.degrau));
            CHECK(distanceXZ(s.porta, s.degrau) <= dados().interiores.alcancePorta());  // sai e já pode voltar
            for (const InteriorAvoid& e : c.evitar) CHECK(distanceXZ(e.pos, s.degrau) >= e.raio);
        }
        const Cena de_novo = montar(seed);
        for (size_t i = 0; i < c.predios.size(); ++i) CHECK(de_novo.predios[i].predio == c.predios[i].predio);
    }
}

TEST_CASE("interiores: as salas ficam fora da cidade e não se encostam") {
    const Cena c = montar(dados().cidade.mundo.seed);
    for (size_t i = 0; i < c.predios.size(); ++i) {
        const AABB a = c.predios[i].sala();
        CHECK(a.min.x > c.cidade.bounds().max.x + 50.0f);
        CHECK(interiorAt(c.predios, c.predios[i].entrada()) == static_cast<int>(i));
        CHECK(interiorAt(c.predios, c.predios[i].degrau) == -1);
        for (size_t j = i + 1; j < c.predios.size(); ++j) {
            const AABB b = c.predios[j].sala();
            CHECK((a.max.z + 5.0f < b.min.z || b.max.z + 5.0f < a.min.z));
        }
    }
}

TEST_CASE("interiores: da porta dá para andar até cada balcão, e o NPC cabe atrás dele") {
    for (const InteriorSite& s : montar(dados().cidade.mundo.seed).predios) {
        CAPTURE(s.def->id);
        const std::vector<AABB> cols = interiorColliders(s, dados().cidade);
        CHECK(livre(cols, s.entrada(), 0.4f));
        const auto chao = alcancaveis(s);
        for (const InteriorCounter& b : s.def->balcoes) {
            CAPTURE(b.id);
            Vec3 npc;
            float yaw = 0.0f;
            REQUIRE(interiorSpot(s, b.id, npc, yaw));
            CHECK(livre(cols, npc, 0.35f));
            const Vec3 cliente = s.toWorld(b.pos + directionFromYaw(b.yaw) * 1.0f);
            CHECK(chega(s, chao, cliente, 0.3f));
            CHECK(distanceXZ(cliente, npc) < 2.2f);  // alcance da conversa
        }
        for (const InteriorSpot& p : s.def->pontos) {
            CAPTURE(p.id);
            CHECK(livre(cols, s.toWorld(p.pos), 0.35f));
            CHECK(chega(s, chao, s.toWorld(p.pos), 0.5f));
        }
        Vec3 nada;
        float y = 0.0f;
        CHECK_FALSE(interiorSpot(s, "nao_existe", nada, y));
    }
}

TEST_CASE("interiores: ninguém atravessa as paredes e a cidade continua com limite") {
    const Cena c = montar(dados().cidade.mundo.seed);
    World w(1);
    popular(w, c);
    const EntityId id = jogador(w, {});
    for (const InteriorSite& s : c.predios) {
        CAPTURE(s.def->id);
        for (const Vec3& dir : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}, Vec3{0.7f, 0, 0.7f}}) {
            w.get(id)->pos = s.entrada();
            andar(w, id, dir, 6.0f);
            CHECK(s.sala().containsXZ(w.get(id)->pos));
            CHECK(w.get(id)->pos.y >= -0.01f);
        }
        // Câmera: o raio para a parede, para o teto e para fora da sala sempre bate em algo.
        const Vec3 olhos = s.entrada() + Vec3{0.0f, 1.6f, 0.0f};
        CHECK(w.raycast(olhos, olhos + Vec3{0.0f, 0.0f, -6.0f}) < 1.0f);
        CHECK(w.raycast(olhos, olhos + Vec3{0.0f, 9.0f, 0.0f}) < 1.0f);
        CHECK(w.raycast(olhos, olhos + Vec3{40.0f, 0.0f, 0.0f}) < 1.0f);
    }
    // Fora das salas, o mapa segura como antes.
    w.get(id)->pos = c.cidade.bounds().max + Vec3{30.0f, 0.0f, 30.0f};
    andar(w, id, {1, 0, 0}, 0.5f);
    CHECK(c.cidade.bounds().containsXZ(w.get(id)->pos));
}

TEST_CASE("interiores: NPC com \"interior\" nasce atrás do balcão e fica lá") {
    const Cena c = montar(dados().cidade.mundo.seed);
    World w(1);
    w.setData(&dados());
    popular(w, c);
    NpcDatabase db;
    std::string err;
    REQUIRE(db.loadFromJson(Json::parse(R"({"npcs":[
        {"id":"a","nome":"A","raca":"anao","dialogo":"x","interior":{"id":"ferraria","ponto":"forja"}},
        {"id":"b","nome":"B","raca":"humano","dialogo":"x","interior":{"id":"ferraria","ponto":"nao_existe"}}]})"), &err));
    NpcSystem npcs;
    Random rng(1);
    std::vector<std::string> avisos;
    const auto ids = NpcSpawner::spawnAll(db, w, npcs, {}, rng, &avisos, "nexo", {}, [&](NpcDef& def, Vec3& out) {
        const int i = interiorIndex(c.predios, def.interior);
        return i >= 0 && interiorSpot(c.predios[static_cast<size_t>(i)], def.ponto, out, def.yaw);
    });
    REQUIRE(ids.size() == 1);  // sem o ponto, avisa e não nasce na rua
    CHECK(avisos.size() == 1);
    const InteriorSite& s = c.predios[static_cast<size_t>(interiorIndex(c.predios, "ferraria"))];
    Vec3 lugar;
    float yaw = 0.0f;
    REQUIRE(interiorSpot(s, "forja", lugar, yaw));
    for (int i = 0; i < 300; ++i) {
        npcs.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
    }
    CHECK(distanceXZ(w.get(ids[0])->pos, lugar) < 0.1f);
    CHECK(w.get(ids[0])->yaw == doctest::Approx(yaw));
}

TEST_CASE("interiores: os NPCs do jogo que moram em prédios nascem todos dentro da sala certa") {
    const Cena c = montar(dados().cidade.mundo.seed);
    World w(1);
    w.setData(&dados());
    popular(w, c);
    NpcDatabase db;
    REQUIRE(db.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/npcs.json"));
    NpcSystem npcs;
    Random rng(1);
    NpcSpawner::spawnAll(db, w, npcs, [](const std::string&, Random&) { return Vec3{}; }, rng, nullptr, "nexo", {},
                         [&](NpcDef& def, Vec3& out) {
        const int i = interiorIndex(c.predios, def.interior);
        return i >= 0 && interiorSpot(c.predios[static_cast<size_t>(i)], def.ponto, out, def.yaw);
    });
    size_t moradores = 0;
    for (const NpcState& s : npcs.npcs()) {
        if (s.def.interior.empty()) continue;
        CAPTURE(s.def.id);
        ++moradores;
        CHECK(interiorAt(c.predios, w.get(s.entity)->pos) == interiorIndex(c.predios, s.def.interior));
    }
    CHECK(moradores == 7);  // shopping (#181) e ferraria (#182)
}

TEST_CASE("interiores: salvar lá dentro volta para o mesmo lugar, e save ruim cai num lugar seguro") {
    const Cena c = montar(dados().cidade.mundo.seed);
    for (size_t i = 0; i < c.predios.size(); ++i) {
        const InteriorSite& s = c.predios[i];
        CAPTURE(s.def->id);
        const Vec3 onde = s.entrada() + Vec3{1.0f, 0.0f, 1.0f};
        const Json j = Json::parse(interiorToJson(s, onde, 0.7f).dump());
        Vec3 pos;
        float yaw = 0.0f;
        CHECK(interiorFromJson(j, c.predios, dados().cidade, pos, yaw) == static_cast<int>(i));
        CHECK(distanceXZ(pos, onde) < 0.01f);
        CHECK(yaw == doctest::Approx(0.7f));

        // Dentro de um balcão, fora da sala ou lixo: entrada.
        const Vec3 balcao = s.def->balcoes[0].pos;
        for (const Json& ruim : {writeVec3(balcao), Json::parse("[500,0,0]"), Json::parse("[0,-9,0]"), Json::parse("[\"a\",0,0]"), Json(3)}) {
            Json k = j;
            k["posicao"] = ruim;
            CHECK(interiorFromJson(k, c.predios, dados().cidade, pos, yaw) == static_cast<int>(i));
            CHECK(distanceXZ(pos, s.entrada()) < 0.01f);
        }
    }
    Vec3 pos;
    float yaw = 0.0f;
    CHECK(interiorFromJson(Json(), c.predios, dados().cidade, pos, yaw) == -1);
    CHECK(interiorFromJson(Json{{"id", "demolido"}}, c.predios, dados().cidade, pos, yaw) == -1);
}

TEST_CASE("interiores: siglas do mapa não se repetem dentro de um mundo") {
    CHECK(initials("Shopping Vértice") == "SV");
    CHECK(initials("Ruínas de Ael'Thirien") == "RA");
    CHECK(initials("Nexo") == "Nex");
    CHECK(initials("Águas Élficas") == "ÁÉ");
    CHECK(initials("").empty());
    const GameData& d = dados();
    std::set<std::string> nexo;
    size_t total = 0;
    for (const District& x : generateCity(d.cidade.mundo.seed, d.cidade).distritos) nexo.insert(initials(x.nome)), ++total;
    for (const InteriorDef& x : d.interiores.all()) nexo.insert(initials(x.letreiro)), ++total;
    CHECK(nexo.size() == total);
    std::set<std::string> eldoria;
    for (const auto& x : d.eldoria.cidade.distritos) eldoria.insert(initials(x.nome));
    CHECK(eldoria.size() == d.eldoria.cidade.distritos.size());
}
