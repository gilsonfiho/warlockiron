#include <doctest/doctest.h>

#include <cmath>

#include "combat/CombatSystem.hpp"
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

// Jogador humano (conselho_neon) olhando para +Z na origem.
EntityId spawnPlayer(World& w, const Vec3& pos = {0, 0, 0}) {
    return w.spawnCharacter("Jogador", "humano", EntityKind::Player, pos, 0.0f);
}

// androide = uniao_sintetica (-40 com conselho_neon: hostil)
EntityId spawnHostil(World& w, const Vec3& pos) {
    return w.spawnCharacter("Sucata", "androide", EntityKind::Npc, pos, kPi);
}

void step(World& w, CombatSystem& c, float seconds, NpcSystem* npcs = nullptr) {
    const int n = static_cast<int>(seconds * 60.0f);
    for (int i = 0; i < n; ++i) {
        if (npcs) npcs->update(w, 1.0f / 60.0f);
        c.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
    }
}
} // namespace

TEST_CASE("combate.json e racas.json trazem armas, regras e resistências") {
    const GameData& d = data();
    REQUIRE(d.combate.armas.size() >= 5);
    const WeaponDef* punhos = d.combate.find("punhos");
    REQUIRE(punhos != nullptr);
    CHECK(punhos->dano > 0.0f);
    CHECK(punhos->alcance > 0.0f);
    CHECK(punhos->recarga > 0.0f);
    CHECK(d.combate.regras.tempoRenascer > 0.0f);
    CHECK(d.combate.ia.raioDesistir > d.combate.ia.raioAgressao);
    // Toda raça aponta para uma arma que existe.
    for (const RaceDef& r : d.racas.all()) {
        INFO("raça " << r.id);
        CHECK(d.combate.find(r.combate.arma) != nullptr);
    }
    const RaceDef* robo = d.racas.find("robo");
    REQUIRE(robo != nullptr);
    CHECK(robo->combate.resistencia("fisico") > 0.0f);
    CHECK(robo->combate.resistencia("energia") < 0.0f);
    CHECK(robo->combate.resistencia("inexistente") == 0.0f);
}

TEST_CASE("Arma inválida no JSON é recusada") {
    CombatDefs d;
    std::string err;
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"armas":[{"id":"x","alcance":0}]})"), &err));
    CHECK_FALSE(err.empty());
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"armas":[{"id":"x"},{"id":"x"}]})"), &err));
    CHECK(d.loadFromJson(Json::parse(R"({"armas":[{"id":"x","dano":3}]})"), &err));
    CHECK(d.weapon("nao_existe").id == "x");
}

TEST_CASE("Dano considera força, multiplicador e resistência da raça") {
    World w(1);
    w.setData(&data());
    CombatSystem c;
    const EntityId pid = spawnPlayer(w);
    const EntityId robo = w.spawnCharacter("R", "robo", EntityKind::Npc, {0, 0, 1}, 0.0f);
    const EntityId holo = w.spawnCharacter("H", "ia_holografica", EntityKind::Npc, {0, 0, 1}, 0.0f);
    const EntityId hum = w.spawnCharacter("U", "humano", EntityKind::Npc, {0, 0, 1}, 0.0f);
    w.get(pid)->classeId.clear();  // só a raça; a classe tem testes próprios
    const Entity& p = *w.get(pid);

    const WeaponDef& punhos = c.weaponFor(w, p);
    CHECK(punhos.id == "punhos");
    // Humano (força 5, sem resistência) recebe o dano base.
    CHECK(c.computeDamage(w, p, *w.get(hum)) == doctest::Approx(punhos.dano));
    // Robô resiste a dano físico.
    CHECK(c.computeDamage(w, p, *w.get(robo)) < punhos.dano);

    // O robô bate mais forte (força 9 e arma pesada).
    const float roboBate = c.computeDamage(w, *w.get(robo), p);
    CHECK(roboBate > punhos.dano);
    // Energia contra holograma: fraco a energia, dano maior que o base da arma.
    Entity& andro = *w.get(w.spawnCharacter("A", "androide", EntityKind::Npc, {0, 0, 1}, 0.0f));
    const WeaponDef& choque = c.weaponFor(w, andro);
    CHECK(choque.tipo == "energia");
    CHECK(c.computeDamage(w, andro, *w.get(holo)) > choque.dano);
    // Dano mínimo vale mesmo com resistência alta.
    CHECK(c.computeDamage(w, p, *w.get(robo)) >= data().combate.regras.danoMinimo);
}

TEST_CASE("Golpe respeita alcance, cone, recarga, energia e facção") {
    World w(1);
    w.setData(&data());
    CombatSystem c;
    const EntityId pid = spawnPlayer(w);
    const EntityId inimigo = spawnHostil(w, {0, 0, 1.2f});
    const float vida0 = w.get(inimigo)->stats.vida;

    bool golpeou = false;
    CHECK(c.attack(w, pid, nullptr, &golpeou) == inimigo);
    CHECK(golpeou);
    CHECK(w.get(inimigo)->stats.vida < vida0);
    CHECK(w.get(inimigo)->combate.ultimoAgressor == pid);
    CHECK(w.get(pid)->combate.golpes == 1);
    CHECK(w.get(pid)->stats.energia < w.get(pid)->stats.energiaMax);

    // Em recarga: nem golpeia.
    CHECK(c.attack(w, pid, nullptr, &golpeou) == kInvalidEntity);
    CHECK_FALSE(golpeou);
    step(w, c, 1.0f);

    // De costas para o alvo: golpeia o ar.
    const float costas = kPi;
    CHECK(c.attack(w, pid, &costas, &golpeou) == kInvalidEntity);
    CHECK(golpeou);
    step(w, c, 1.0f);

    // Longe demais.
    w.get(inimigo)->pos = Vec3{0, 0, 5};
    const float frente = 0.0f;
    CHECK(c.attack(w, pid, &frente) == kInvalidEntity);
    step(w, c, 1.0f);

    // Sem energia não golpeia.
    w.get(inimigo)->pos = Vec3{0, 0, 1.2f};
    w.get(pid)->stats.energia = 0.0f;
    CHECK(c.attack(w, pid, &frente, &golpeou) == kInvalidEntity);
    CHECK_FALSE(golpeou);

    // Aliado (anão do Clã da Forja) não apanha.
    World w2(1);
    w2.setData(&data());
    const EntityId p2 = spawnPlayer(w2);
    const EntityId aliado = w2.spawnCharacter("Brokk", "anao", EntityKind::Npc, {0, 0, 1.0f}, 0.0f);
    CHECK_FALSE(c.canHarm(w2, *w2.get(p2), *w2.get(aliado)));
    CHECK(c.attack(w2, p2) == kInvalidEntity);
    CHECK(w2.get(aliado)->stats.vida == w2.get(aliado)->stats.vidaMax);
}

TEST_CASE("Parede no meio bloqueia o golpe") {
    World w(1);
    w.setData(&data());
    CombatSystem c;
    const EntityId pid = spawnPlayer(w);
    const EntityId inimigo = spawnHostil(w, {0, 0, 1.6f});
    w.addCollider(AABB{{-2, 0, 0.75f}, {2, 3, 0.85f}});
    CHECK(c.attack(w, pid) == kInvalidEntity);
    CHECK(w.get(inimigo)->stats.vida == w.get(inimigo)->stats.vidaMax);
}

TEST_CASE("Morte, gancho onKill e renascimento do jogador no ponto seguro") {
    World w(1);
    w.setData(&data());
    CombatSystem c;
    const Vec3 seguro{30, 0, -12};
    c.setRespawnPoint(seguro, 1.0f);
    const EntityId pid = spawnPlayer(w);
    const EntityId inimigo = spawnHostil(w, {0, 0, 1.0f});

    int mortes = 0;
    EntityId matador = kInvalidEntity;
    c.onKill = [&](const CombatEvent& ev) {
        ++mortes;
        matador = ev.atacante;
    };

    Entity& p = *w.get(pid);
    c.applyDamage(w, p, p.stats.vidaMax * 2.0f, inimigo);
    CHECK_FALSE(p.combate.vivo);
    CHECK(p.stats.vida == 0.0f);
    CHECK(mortes == 1);
    CHECK(matador == inimigo);

    // Morto não anda nem golpeia.
    MoveInput in;
    in.direcao = Vec3{1, 0, 0};
    w.setInput(pid, in);
    step(w, c, 1.0f);
    CHECK(w.get(pid)->pos.x == doctest::Approx(0.0f));
    CHECK(c.attack(w, pid) == kInvalidEntity);

    const auto eventos = c.takeEvents();
    REQUIRE(eventos.size() == 2);
    CHECK(eventos[0].tipo == CombatEventType::Acerto);
    CHECK(eventos[1].tipo == CombatEventType::Morte);
    CHECK(c.events().empty());

    step(w, c, data().combate.regras.tempoRenascer + 0.1f);
    const Entity& r = *w.get(pid);
    CHECK(r.combate.vivo);
    CHECK(r.combate.renascimentos == 1);
    CHECK(r.pos.x == doctest::Approx(seguro.x));
    CHECK(r.pos.z == doctest::Approx(seguro.z));
    CHECK(r.stats.vida == doctest::Approx(r.stats.vidaMax * data().combate.regras.vidaAoRenascer));
}

TEST_CASE("Vida regenera fora de combate") {
    World w(1);
    w.setData(&data());
    CombatSystem c;
    const EntityId pid = spawnPlayer(w);
    Entity& p = *w.get(pid);
    c.applyDamage(w, p, 30.0f, kInvalidEntity);
    const float ferido = p.stats.vida;
    step(w, c, data().combate.regras.esperaRegen * 0.5f);
    CHECK(w.get(pid)->stats.vida == doctest::Approx(ferido));
    step(w, c, data().combate.regras.esperaRegen + 2.0f);
    CHECK(w.get(pid)->stats.vida > ferido);
}

TEST_CASE("IA hostil persegue, ataca, causa dano e volta para casa") {
    World w(3);
    w.setData(&data());
    CombatSystem c;
    NpcSystem npcs(5);
    npcs.setCombat(&c);
    const EntityId pid = spawnPlayer(w, {0, 0, 0});

    NpcDef d;
    d.id = "capanga";
    d.nome = "Capanga";
    d.raca = "androide";
    d.faccao = "uniao_sintetica";
    d.comportamento = NpcBehavior::Parado;
    const Vec3 casa{0, 0, 6};
    const EntityId nid = npcs.spawn(w, d, casa);
    CHECK(w.get(nid)->combate.temCasa);

    // Dentro do raio de agressão: corre até o jogador e bate.
    const float vida0 = w.get(pid)->stats.vida;
    step(w, c, 4.0f, &npcs);
    CHECK(npcs.find(nid)->emCombate);
    CHECK(distanceXZ(w.get(nid)->pos, w.get(pid)->pos) < 2.5f);
    CHECK(w.get(pid)->stats.vida < vida0);
    CHECK(w.get(nid)->combate.golpes > 0);

    // O jogador foge para longe: o NPC desiste e volta para casa.
    w.get(pid)->pos = Vec3{0, 0, -60};
    step(w, c, 8.0f, &npcs);
    const NpcState* s = npcs.find(nid);
    CHECK_FALSE(s->emCombate);
    CHECK_FALSE(s->voltando);
    CHECK(distanceXZ(w.get(nid)->pos, casa) < 1.0f);
    CHECK(w.get(nid)->stats.vida == w.get(nid)->stats.vidaMax);
}

TEST_CASE("Jogador mata o NPC hostil, que renasce em casa") {
    World w(3);
    w.setData(&data());
    CombatSystem c;
    NpcSystem npcs(5);
    npcs.setCombat(&c);
    const EntityId pid = spawnPlayer(w);
    NpcDef d;
    d.id = "alvo";
    d.nome = "Alvo";
    d.raca = "androide";
    d.faccao = "uniao_sintetica";
    const Vec3 casa{0, 0, 1.3f};
    const EntityId nid = npcs.spawn(w, d, casa);
    w.get(pid)->stats.vida = w.get(pid)->stats.vidaMax = 1e6f;  // aguenta a briga

    int golpes = 0;
    while (w.get(nid)->combate.vivo && golpes < 200) {
        const Vec3 para = w.get(nid)->pos - w.get(pid)->pos;
        const float mira = yawFromDirection(para);
        w.get(pid)->stats.energia = w.get(pid)->stats.energiaMax;
        c.attack(w, pid, &mira);
        step(w, c, 0.6f, &npcs);
        ++golpes;
    }
    CHECK_FALSE(w.get(nid)->combate.vivo);
    CHECK_FALSE(npcs.find(nid)->emCombate);
    w.get(nid)->pos = Vec3{9, 0, 9};
    step(w, c, data().combate.regras.tempoRenascerNpc + 0.5f, &npcs);
    const Entity& n = *w.get(nid);
    CHECK(n.combate.vivo);
    CHECK(distanceXZ(n.pos, casa) < 0.5f);
    CHECK(n.stats.vida == doctest::Approx(n.stats.vidaMax));
}

TEST_CASE("NPC morto ou em combate não pode ser alvo de conversa") {
    World w(3);
    w.setData(&data());
    CombatSystem c;
    NpcSystem npcs(5);
    npcs.setCombat(&c);
    const EntityId pid = spawnPlayer(w);
    NpcDef d;
    d.id = "vendedor";
    d.nome = "Vendedor";
    d.raca = "anao";  // aliado
    const EntityId nid = npcs.spawn(w, d, {0, 0, 1.2f});
    InteractionSystem inter;
    CHECK(inter.findTarget(w, npcs) == nid);
    c.applyDamage(w, *w.get(nid), 1e6f, pid);
    CHECK(inter.findTarget(w, npcs) == kInvalidEntity);
}
