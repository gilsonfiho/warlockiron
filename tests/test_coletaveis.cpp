// [coletaveis] #179: poucos itens escondidos, todos alcançáveis, que não voltam depois de pegos.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "city/CityGenerator.hpp"
#include "item/Collectible.hpp"
#include "item/GroundLoot.hpp"
#include "mount/Mount.hpp"
#include "realm/EldoriaGenerator.hpp"
#include "save/SaveGame.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
constexpr float kDt = 1.0f / 60.0f;

GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

size_t quantos(const std::string& mundo) {
    const auto& v = dados().coletaveis.all();
    return static_cast<size_t>(std::count_if(v.begin(), v.end(), [&](const CollectibleDef& c) { return c.mundo == mundo; }));
}

EntityId jogador(World& w, const Vec3& pos) {
    const EntityId id = w.spawnCharacter("Teste", "humano", EntityKind::Player, pos);
    w.setPlayerId(id);
    w.get(id)->progresso.nivel = 10;
    return id;
}

bool aoAlcance(const World& w, EntityId id, const CollectibleSite& s) {
    GroundLoot chao;
    chao.place(s.def->itens.front(), s.pos, s.def->id);
    return chao.nearest(w.get(id)->pos, dados().itens.config().raioColeta, id) != nullptr;
}

// Voa até em cima do item, desce, desmonta e continua lá.
bool chegaVoando(World& w, const CollectibleSite& s) {
    const EntityId id = jogador(w, {s.pos.x, s.pos.y + 12.0f, s.pos.z});
    w.get(id)->noChao = true;
    const MountDef* m = dados().montarias.find("hipogrifo");
    REQUIRE(m);
    REQUIRE(s.pos.y + 2.0f < m->altitudeMax);
    REQUIRE(mountUp(w, *w.get(id), *m) == MountResult::Ok);
    MoveInput in;
    in.descer = true;
    for (int i = 0; i < 360; ++i) {
        w.setInput(id, in);
        w.update(kDt);
    }
    bool ok = dismount(w, *w.get(id)) == MountResult::Ok;
    w.setInput(id, MoveInput{});
    for (int i = 0; i < 60; ++i) w.update(kDt);
    ok = ok && std::fabs(w.get(id)->pos.y - s.pos.y) < 0.4f && aoAlcance(w, id, s);
    w.remove(id);
    return ok;
}

// Parte do chão, corre na direção do item e pula. Serve qualquer lado.
bool chegaPulando(World& w, const CityLayout& cidade, const CollectibleSite& s) {
    for (int k = 0; k < 16; ++k) {
        const float a = static_cast<float>(k) * kPi / 8.0f;
        Vec3 de = s.pos + Vec3{std::cos(a), 0.0f, std::sin(a)} * 4.5f;
        de.y = w.groundHeight(de);
        if (!cidade.isFree(de, 0.5f)) continue;
        const EntityId id = jogador(w, de);
        bool chegou = false;
        for (int i = 0; i < 240 && !chegou; ++i) {
            MoveInput in;
            in.direcao = s.pos - w.get(id)->pos;
            in.direcao.y = 0.0f;
            in.pular = distanceXZ(s.pos, w.get(id)->pos) < 3.0f;
            w.setInput(id, in);
            w.update(kDt);
            const Entity& e = *w.get(id);
            chegou = e.noChao && std::fabs(e.pos.y - s.pos.y) < 0.1f && aoAlcance(w, id, s);
        }
        w.remove(id);
        if (chegou) return true;
    }
    return false;
}

void conferir(const std::string& mundo, const CityLayout& cidade) {
    std::vector<std::string> avisos;
    const std::vector<CollectibleSite> sites = placeCollectibles(dados().coletaveis, mundo, cidade, &avisos);
    for (const std::string& a : avisos) FAIL_CHECK(a);
    CHECK(sites.size() == quantos(mundo));
    World w;
    w.setData(&dados());
    cidade.applyTo(w);
    for (size_t i = 0; i < sites.size(); ++i) {
        const CollectibleSite& s = sites[i];
        CAPTURE(s.def->id);
        for (size_t j = 0; j < i; ++j) CHECK(distanceXZ(s.pos, sites[j].pos) > 20.0f);
        CHECK(cidade.limites.containsXZ(s.pos));
        CHECK((s.def->onde == CollectibleSpot::Telhado ? chegaVoando(w, s) : chegaPulando(w, cidade, s)));
    }
}
} // namespace

TEST_CASE("coletáveis: poucos, e a maioria é arma ou armadura") {
    const auto& v = dados().coletaveis.all();
    CHECK(v.size() >= 6);
    CHECK(v.size() <= 20);
    size_t equipamento = 0;
    for (const CollectibleDef& c : v) {
        const ItemType t = dados().itens.find(c.itens.front())->tipo;
        if (t == ItemType::Arma || t == ItemType::Armadura) ++equipamento;
    }
    CHECK(equipamento * 2 > v.size());
}

TEST_CASE("coletáveis: todos alcançáveis no Nexo, em várias cidades") {
    for (uint64_t seed : {dados().cidade.mundo.seed, uint64_t{1}, uint64_t{2}, uint64_t{42}}) {
        CAPTURE(seed);
        conferir("nexo", generateCity(seed, dados().cidade));
    }
}

TEST_CASE("coletáveis: todos alcançáveis em Eldoria") {
    conferir("eldoria", generateEldoria(dados().eldoria.seed, dados().eldoria).layout);
}

TEST_CASE("coletáveis: mesma cidade, mesmos lugares") {
    const CityLayout c = generateCity(7, dados().cidade);
    const auto a = placeCollectibles(dados().coletaveis, "nexo", c);
    const auto b = placeCollectibles(dados().coletaveis, "nexo", generateCity(7, dados().cidade));
    REQUIRE(a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) CHECK(length(a[i].pos - b[i].pos) < 1e-4f);
}

TEST_CASE("coletáveis: cada raça recebe algo que pode usar") {
    for (const RaceDef& r : dados().racas.all()) {
        for (const CollectibleDef& c : dados().coletaveis.all()) {
            CAPTURE(r.id);
            CAPTURE(c.id);
            const ItemDef* d = collectibleItem(c, dados().itens, r.id);
            REQUIRE(d);
            const auto& racas = d->requisitos.racas;
            CHECK((racas.empty() || std::find(racas.begin(), racas.end(), r.id) != racas.end()));
        }
    }
}

TEST_CASE("coletáveis: não somem com o tempo e o saque comum some") {
    GroundLoot chao;
    const uint32_t fixo = chao.place("pistola_neon", {1.0f, 20.0f, 1.0f}, "ponto");
    chao.drop("nanomedkit", 1, Vec3{});
    chao.update(10000.0f, 180.0f);
    REQUIRE(chao.all().size() == 1);
    CHECK(chao.find(fixo)->ponto == "ponto");
    CHECK(chao.nearest({1.0f, 0.15f, 1.0f}, 1.6f) == nullptr);  // da calçada não se pega o do telhado
    CHECK(chao.nearest({1.0f, 20.0f, 1.0f}, 1.6f) != nullptr);
}

TEST_CASE("coletáveis: os já pegos vão no save, e save antigo começa sem nenhum") {
    SaveData s;
    const std::set<std::string> pegos{"centro_telhado", "bosque_pedra"};
    s.extra["coletaveis"] = collectedToJson(pegos);
    const SaveData lido = saveFromJson(Json::parse(saveToJson(s).dump()));
    CHECK(collectedFromJson(lido.extra["coletaveis"]) == pegos);
    CHECK(collectedFromJson(Json()).empty());
    CHECK(collectedFromJson(Json{{"x", 1}}).empty());
    CHECK(collectedFromJson(Json::array({1, "a", nullptr})) == std::set<std::string>{"a"});
}

TEST_CASE("coletáveis: dados errados são recusados com o id do ponto") {
    const ItemRegistry& itens = dados().itens;
    auto recusa = [&](Json ponto) {
        CollectibleDatabase db;
        std::string err;
        const bool ok = db.loadFromJson(Json{{"pontos", Json::array({ponto})}}, itens, &err);
        return !ok && err.find("p1") != std::string::npos;
    };
    const Json bom{{"id", "p1"}, {"distrito", "centro_neon"}, {"onde", "telhado"}, {"itens", {"pistola_neon"}}};
    CHECK_FALSE(recusa(bom));
    for (const auto& [campo, valor] : std::vector<std::pair<std::string, Json>>{
             {"onde", "nuvem"}, {"itens", Json::array()}, {"itens", {"nao_existe"}}, {"itens", {"selo_do_pacto"}}, {"altura", {9, 2}}}) {
        Json ruim = bom;
        ruim[campo] = valor;
        CHECK(recusa(ruim));
    }
}
