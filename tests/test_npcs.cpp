#include <algorithm>
#include <fstream>
#include <doctest/doctest.h>

#include <cmath>
#include <map>
#include <set>

#include "dialogue/Dialogue.hpp"
#include "npc/Interaction.hpp"
#include "npc/NpcSystem.hpp"
#include "realm/EldoriaGenerator.hpp"

using namespace warlock;

namespace {
const std::string kAssets = WARLOCK_TEST_ASSETS;

GameData& data() {
    static GameData d;
    static bool loaded = d.loadAll(kAssets);
    (void)loaded;
    return d;
}

void step(World& w, NpcSystem& npcs, float seconds) {
    const int n = static_cast<int>(seconds * 60.0f);
    for (int i = 0; i < n; ++i) {
        npcs.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
    }
}

NpcDef baseDef(const std::string& id, NpcBehavior b) {
    NpcDef d;
    d.id = id;
    d.nome = id;
    d.raca = "humano";
    d.faccao = "cidadaos";
    d.comportamento = b;
    d.esperaMin = d.esperaMax = 0.2f;
    return d;
}
} // namespace

TEST_CASE("Patrulha chega a todos os waypoints em loop") {
    World w(7);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef d = baseDef("guarda", NpcBehavior::Patrulha);
    d.patrulha = {{0, 0, 0}, {5, 0, 0}, {5, 0, 5}};
    d.olharJogador = false;
    const Vec3 origem{10, 0, 10};
    const EntityId id = npcs.spawn(w, d, origem);

    std::set<int> visitados;
    int voltas = 0;
    int ultimo = 0;
    for (int i = 0; i < 60 * 30; ++i) {
        npcs.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
        const NpcState* s = npcs.find(id);
        if (s->waypoint != ultimo) {
            // Ao trocar de waypoint, o NPC está em cima do anterior.
            const Vec3 alvo = origem + d.patrulha[static_cast<size_t>(ultimo)];
            CHECK(distanceXZ(w.get(id)->pos, alvo) < 0.8f);
            visitados.insert(ultimo);
            if (s->waypoint == 0) ++voltas;
            ultimo = s->waypoint;
        }
    }
    CHECK(visitados.size() == 3);
    CHECK(voltas >= 1);
    CHECK(npcs.find(id)->pontosDescartados == 0);
}

TEST_CASE("Patrulha vai-e-volta inverte o sentido nas pontas") {
    World w(7);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef d = baseDef("vigia", NpcBehavior::Patrulha);
    d.patrulha = {{0, 0, 0}, {4, 0, 0}, {8, 0, 0}};
    d.patrulhaVaiEVolta = true;
    d.olharJogador = false;
    const EntityId id = npcs.spawn(w, d, {});
    std::vector<int> ordem{0};
    for (int i = 0; i < 60 * 25 && ordem.size() < 6; ++i) {
        npcs.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
        const int wp = npcs.find(id)->waypoint;
        if (wp != ordem.back()) ordem.push_back(wp);
    }
    CHECK(ordem == std::vector<int>{0, 1, 2, 1, 0, 1});
}

TEST_CASE("Vagar respeita o raio em volta da origem") {
    World w(3);
    w.setData(&data());
    NpcSystem npcs(99);
    NpcDef d = baseDef("andarilho", NpcBehavior::Vagando);
    d.raioVagar = 4.0f;
    d.ritmo = 1.0f;
    const Vec3 origem{-20, 0, 5};
    const EntityId id = npcs.spawn(w, d, origem);
    float maxDist = 0.0f;
    std::set<std::pair<int, int>> celulas;  // confere que ele anda de verdade
    for (int i = 0; i < 60 * 40; ++i) {
        npcs.update(w, 1.0f / 60.0f);
        w.update(1.0f / 60.0f);
        const Vec3 p = w.get(id)->pos;
        maxDist = std::max(maxDist, distanceXZ(p, origem));
        celulas.insert({static_cast<int>(std::floor(p.x)), static_cast<int>(std::floor(p.z))});
        const NpcState* s = npcs.find(id);
        if (s->temAlvo) CHECK(distanceXZ(s->alvo, origem) <= d.raioVagar + 1e-3f);
    }
    CHECK(maxDist <= d.raioVagar + 0.5f);
    CHECK(maxDist > 1.0f);
    CHECK(celulas.size() > 5);
}

TEST_CASE("Vagando preso numa parede desiste do ponto") {
    World w(3);
    w.setData(&data());
    NpcSystem npcs(5);
    NpcDef d = baseDef("teimoso", NpcBehavior::Vagando);
    d.raioVagar = 6.0f;
    const EntityId id = npcs.spawn(w, d, {});
    // Força um alvo atrás de uma parede (como se a cidade tivesse mudado).
    w.addCollider(AABB{{-10, 0, 1}, {10, 5, 2}});
    NpcState* s = npcs.find(id);
    s->espera = 0.0f;
    s->alvo = {0, 0, 4};
    s->temAlvo = true;
    step(w, npcs, 3.0f);
    CHECK(npcs.find(id)->pontosDescartados >= 1);
    CHECK(w.get(id)->pos.z < 1.0f);
}

TEST_CASE("NPC parado vira suavemente para o jogador e volta depois") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef d = baseDef("vendedor", NpcBehavior::Parado);
    d.distanciaOlhar = 4.0f;
    d.yaw = 0.0f;  // olhando para +Z
    const EntityId npc = npcs.spawn(w, d, {});
    const EntityId pl = w.spawnCharacter("Rook", "humano", EntityKind::Player, {3, 0, 0});

    npcs.update(w, 1.0f / 60.0f);
    const float yaw1 = w.get(npc)->yaw;
    CHECK(yaw1 > 0.0f);           // começou a virar...
    CHECK(yaw1 < kPi / 2 - 0.1f); // ...mas não de uma vez
    step(w, npcs, 1.0f);
    CHECK(w.get(npc)->yaw == doctest::Approx(kPi / 2).epsilon(0.01));
    CHECK(npcs.find(npc)->olhandoJogador);
    CHECK(distanceXZ(w.get(npc)->pos, {}) < 0.01f);  // virar não é andar

    w.get(pl)->pos = {30, 0, 0};
    step(w, npcs, 2.0f);
    CHECK(std::fabs(angleDelta(w.get(npc)->yaw, 0.0f)) < 0.05f);
    CHECK_FALSE(npcs.find(npc)->olhandoJogador);
}

TEST_CASE("Olhar para o jogador interrompe a patrulha; hostil ignora e só resmunga") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef amigo = baseDef("amigo", NpcBehavior::Patrulha);
    amigo.faccao = "cla_forja";  // amigável com conselho_neon
    amigo.patrulha = {{0, 0, 0}, {0, 0, 10}};
    amigo.falas.amigavel = "Olá, {jogador}!";
    amigo.falas.hostil = "Some.";
    NpcDef rival = amigo;
    rival.id = rival.nome = "rival";
    rival.faccao = "uniao_sintetica";  // hostil com conselho_neon
    const EntityId a = npcs.spawn(w, amigo, {0, 0, 0});
    const EntityId r = npcs.spawn(w, rival, {6, 0, 0});
    w.spawnCharacter("Rook", "humano", EntityKind::Player, {3, 0, 1}, 0.0f, "conselho_neon");

    step(w, npcs, 2.0f);
    const NpcState* sa = npcs.find(a);
    const NpcState* sr = npcs.find(r);
    CHECK(sa->atitude == Attitude::Amigavel);
    CHECK(sr->atitude == Attitude::Hostil);
    CHECK(sa->olhandoJogador);
    CHECK_FALSE(sr->olhandoJogador);
    CHECK(sa->fala == "Olá, Rook!");
    CHECK(sr->fala == "Some.");
    CHECK(w.get(a)->pos.z < 0.5f);  // parou para olhar
    CHECK(w.get(r)->pos.z > 2.0f);  // rival seguiu a ronda
}

TEST_CASE("Em diálogo o NPC para e encara o jogador, mesmo hostil") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef d = baseDef("andarilho", NpcBehavior::Vagando);
    d.faccao = "uniao_sintetica";
    const EntityId npc = npcs.spawn(w, d, {});
    w.spawnCharacter("Rook", "humano", EntityKind::Player, {0, 0, -2}, 0.0f, "conselho_neon");
    npcs.setInDialogue(npc, true);
    step(w, npcs, 1.5f);
    CHECK(w.get(npc)->velocidadeAtual < 0.05f);
    CHECK(std::fabs(angleDelta(w.get(npc)->yaw, kPi)) < 0.05f);
    CHECK(NpcSystem::dialogueIdFor(*npcs.find(npc)) == d.dialogo);
}

TEST_CASE("Spawner usa posição fixa ou o ponto do distrito") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDatabase db;
    REQUIRE(db.loadFromJson(Json::parse(R"({"npcs":[
        {"id":"a","nome":"A","raca":"orc","distrito":"zona_industrial"},
        {"id":"b","nome":"B","raca":"elfo","distrito":"bosque_sintetico","posicao":[1,0,2]},
        {"id":"c","nome":"C","raca":"dragao","distrito":"centro_neon"}
    ]})")));
    std::vector<std::string> pedidos, avisos;
    Random rng(4);
    const auto ids = NpcSpawner::spawnAll(db, w, npcs,
        [&](const std::string& distrito, Random&) {
            pedidos.push_back(distrito);
            return Vec3{50, 0, 50};
        }, rng, &avisos);
    REQUIRE(ids.size() == 2);
    CHECK(pedidos == std::vector<std::string>{"zona_industrial"});
    CHECK(w.get(ids[0])->pos == Vec3{50, 0, 50});
    CHECK(w.get(ids[0])->faccaoId == "horda_ferrugem");  // padrão da raça
    CHECK(w.get(ids[1])->pos == Vec3{1, 0, 2});
    CHECK(avisos.size() == 1);
}

TEST_CASE("Spawn de todos os NPCs do jogo") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    Random rng(1);
    const auto ids = NpcSpawner::spawnAll(db, w, npcs,
        [](const std::string&, Random& r) { return Vec3{r.range(-5, 5), 0, r.range(-5, 5)}; },
        rng);
    // [eldoria] cada mundo cria só os seus NPCs; juntos, todos.
    const auto idsEldoria = NpcSpawner::spawnAll(db, w, npcs,
        [](const std::string&, Random& r) { return Vec3{r.range(-5, 5), 0, r.range(-5, 5)}; },
        rng, nullptr, "eldoria");
    // [chefe] quem vive na câmara ("limiar") só nasce quando o jogador desce
    const auto naCamara = std::count_if(db.all().begin(), db.all().end(), [](const NpcDef& n) { return n.mundo == "limiar"; });
    // [interiores] quem mora num prédio só nasce com a sala (coberto em test_interiores.cpp)
    const auto emPredio = std::count_if(db.all().begin(), db.all().end(), [](const NpcDef& n) { return !n.interior.empty(); });
    CHECK(ids.size() + idsEldoria.size() + static_cast<size_t>(naCamara + emPredio) == db.size());
    CHECK(idsEldoria.size() >= 3);
    step(w, npcs, 5.0f);  // sem jogador: IA roda sem travar
    for (EntityId id : ids) CHECK(w.get(id)->pos.y == doctest::Approx(0.0f));
}

TEST_CASE("Modelo opcional do NPC vai para a entidade e o arquivo existe") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    int comModelo = 0;
    for (const NpcDef& d : db.all()) {
        if (d.modelo.empty()) continue;
        ++comModelo;
        const EntityId id = npcs.spawn(w, d, Vec3{0, 0, 0});
        CHECK(w.get(id)->modelo == d.modelo);
        CHECK_MESSAGE(std::ifstream(pathFromUtf8(kAssets + "/" + d.modelo), std::ios::binary).good(), d.modelo);
    }
    CHECK(comModelo >= 4);
}

TEST_CASE("Interação escolhe o NPC mais próximo à frente do jogador") {
    World w(1);
    w.setData(&data());
    NpcSystem npcs(1);
    NpcDef d = baseDef("x", NpcBehavior::Parado);
    const EntityId longe = npcs.spawn(w, d, {0, 0, 2.6f});
    const EntityId perto = npcs.spawn(w, d, {0.5f, 0, 1.6f});
    const EntityId atras = npcs.spawn(w, d, {0, 0, -1.4f});
    const EntityId fora = npcs.spawn(w, d, {0, 0, 6.0f});
    (void)fora;
    const EntityId pl = w.spawnCharacter("Rook", "humano", EntityKind::Player, {}, 0.0f);

    InteractionSystem inter;
    CHECK(inter.findTarget(w, npcs) == perto);
    w.get(perto)->pos = {0, 0, 20};
    CHECK(inter.findTarget(w, npcs) == longe);
    w.get(longe)->pos = {0, 0, 20};
    CHECK(inter.findTarget(w, npcs) == kInvalidEntity);  // o de trás não conta
    w.get(pl)->yaw = kPi;                                 // vira para trás
    CHECK(inter.findTarget(w, npcs) == atras);
}

TEST_CASE("Conversa trava o NPC e aplica o diálogo hostil") {
    World w(1);
    w.setData(&data());
    GameData& gd = data();
    NpcSystem npcs(1);
    DialogueRegistry reg;
    REQUIRE(reg.loadDirectory(kAssets + "/data/dialogos"));
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    const EntityId sete = npcs.spawn(w, *db.find("s7_sete"), {0, 0, 2});
    w.spawnCharacter("Rook", "humano", EntityKind::Player, {}, 0.0f, "conselho_neon");
    // Sem passo da IA antes: a conversa calcula a atitude na hora.

    FactionSystem fac = gd.faccoes;  // cópia: não suja os outros testes
    std::set<std::string> flags;
    Conversation conv;
    REQUIRE(conv.begin(w, npcs, reg, sete, &fac, &flags));
    CHECK(npcs.find(sete)->emDialogo);
    CHECK(conv.session().def()->id == "s7_sete_hostil");
    const int antes = fac.relation("uniao_sintetica", "conselho_neon");
    REQUIRE(conv.choose(0, npcs));  // "Eu não sou como eles."
    REQUIRE(conv.choose(0, npcs));  // "Feito."
    CHECK_FALSE(conv.active());
    CHECK_FALSE(npcs.find(sete)->emDialogo);
    CHECK(fac.relation("uniao_sintetica", "conselho_neon") == antes + 15);
    CHECK(flags.count("panfleto_sete") == 1);
}

// ---------------------------------------------------------------------------
// [eldoria] NPCs de Eldoria (#83)
// ---------------------------------------------------------------------------

namespace {
std::vector<const NpcDef*> npcsDeEldoria(const NpcDatabase& db) {
    std::vector<const NpcDef*> out;
    for (const NpcDef& n : db.all()) {
        if (n.mundo == "eldoria") out.push_back(&n);
    }
    return out;
}

std::string textoDoDialogo(const DialogueDef& d) {
    std::string t;
    for (const auto& [id, no] : d.nos) {
        t += no.texto + "\n";
        for (const auto& op : no.opcoes) t += op.texto + "\n";
    }
    return t;
}
} // namespace

TEST_CASE("Eldoria: cada região tem ao menos 2 NPCs com facção, distrito e diálogo válidos") {
    const GameData& d = data();
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    DialogueRegistry reg;
    REQUIRE(reg.loadDirectory(kAssets + "/data/dialogos"));

    std::map<std::string, int> porRegiao;
    const auto lista = npcsDeEldoria(db);
    CHECK(lista.size() >= 17);  // 3 originais + 14 novos
    for (const NpcDef* n : lista) {
        INFO("npc " << n->id);
        CHECK(d.eldoria.cidade.findDistrict(n->distrito) != nullptr);
        CHECK(d.eldoria.region(n->distrito) != nullptr);
        if (!n->faccao.empty()) CHECK(d.faccoes.find(n->faccao) != nullptr);
        CHECK(d.racas.find(n->raca) != nullptr);
        CHECK_FALSE(n->descricao.empty());
        CHECK_FALSE(n->falas.neutro.empty());
        CHECK_FALSE(n->falas.amigavel.empty());
        CHECK_FALSE(n->falas.hostil.empty());
        ++porRegiao[n->distrito];
        // perto_de: a estrutura precisa existir na região.
        if (!n->pertoDe.empty()) {
            bool achou = false;
            const EldoriaRegion* r = d.eldoria.region(n->distrito);
            for (const EldoriaStructure& e : r->estruturas) achou = achou || e.modelo == n->pertoDe;
            CHECK_MESSAGE(achou, n->pertoDe);
        }
        if (n->comportamento == NpcBehavior::Patrulha) CHECK(n->patrulha.size() >= 2);

        // Diálogo: ramos por raça e por atitude, um nó de lore e uma fala sobre o Nexo.
        const DialogueDef* dlg = reg.find(n->dialogo);
        REQUIRE(dlg);
        CHECK(dlg->nos.size() >= 8);
        bool porRaca = false, porAtitude = false;
        for (const auto& e : dlg->entradas) {
            for (const auto& c : e.condicoes) {
                porRaca = porRaca || c.tipo == DialogueCondition::Tipo::RacaJogador;
                porAtitude = porAtitude || c.tipo == DialogueCondition::Tipo::Atitude;
            }
        }
        CHECK(porRaca);
        CHECK(porAtitude);
        const std::string texto = textoDoDialogo(*dlg);
        CHECK(texto.find("Nexo") != std::string::npos);
        // O mistério da Convergência fica para a campanha: nada de Entremundo nem de resposta pronta.
        CHECK(texto.find("Entremundo") == std::string::npos);
        CHECK(texto.find("misterio") == std::string::npos);
    }
    for (const auto& [regiao, qtd] : porRegiao) CHECK_MESSAGE(qtd >= 2, regiao);
    CHECK(porRegiao.size() == 5);
}

TEST_CASE("Eldoria: NPCs só nascem em Eldoria e fora de estruturas e do portal") {
    const GameData& d = data();
    NpcDatabase db;
    REQUIRE(db.loadFromFile(kAssets + "/data/npcs.json"));
    const EldoriaWorld w = generateEldoria(d.eldoria.seed, d.eldoria);
    const CityLayout& layout = w.layout;

    for (uint64_t semente : {1u, 2u, 3412u, 99u}) {
        World world(semente);
        world.setData(&d);
        NpcSystem npcs(semente);
        Random rng(semente ^ 0x4E5043u);
        std::vector<std::string> avisos;
        const auto ids = NpcSpawner::spawnAll(
            db, world, npcs, [&](const std::string& dist, Random& r) { return layout.randomWalkablePoint(dist, r); },
            rng, &avisos, "eldoria",
            [&](const NpcDef& def, Random& r, Vec3& out) {
                return layout.pointNearModel(def.distrito, def.pertoDe, def.pertoIndice, def.pertoMin,
                                             def.pertoMax, r, out);
            });
        for (const auto& a : avisos) MESSAGE(a);
        CHECK(avisos.empty());  // toda estrutura pedida em perto_de foi encontrada
        CHECK(ids.size() == npcsDeEldoria(db).size());
        for (const EntityId id : ids) {
            const NpcState* s = npcs.find(id);
            REQUIRE(s);
            INFO("semente " << semente << " npc " << s->def.id);
            CHECK(s->def.mundo == "eldoria");
            CHECK(layout.isFree(s->origem, 0.5f));
            CHECK(distanceXZ(s->origem, w.ancora.pos) > w.ancora.raio + 1.5f);
            const District* dist = layout.districtAt(s->origem);
            REQUIRE(dist);
            CHECK(dist->id == s->def.distrito);
        }
    }

    // Nenhum deles nasce no Nexo.
    World cidade(5);
    cidade.setData(&d);
    NpcSystem npcs(5);
    Random rng(5);
    const auto nexo = NpcSpawner::spawnAll(db, cidade, npcs, [&](const std::string&, Random&) { return Vec3{0, 0, 0}; },
                                           rng, nullptr, "nexo");
    for (const EntityId id : nexo) CHECK(npcs.find(id)->def.mundo == "nexo");
}

TEST_CASE("Eldoria: perto_de aceita texto e objeto, e pointNearModel respeita a distância") {
    NpcDatabase db;
    std::string err;
    REQUIRE_MESSAGE(db.loadFromJson(Json::parse(R"({"npcs":[
        {"id":"a","nome":"A","raca":"orc","perto_de":"vd_tavern_blue"},
        {"id":"b","nome":"B","raca":"orc","perto_de":{"modelo":"vd_tent","indice":2,"distancia":[2,5]}}]})"), &err), err);
    CHECK(db.find("a")->pertoDe == "vd_tavern_blue");
    CHECK(db.find("b")->pertoIndice == 2);
    CHECK(db.find("b")->pertoMin == doctest::Approx(2.0f));
    CHECK(db.find("b")->pertoMax == doctest::Approx(5.0f));

    const GameData& d = data();
    const EldoriaWorld w = generateEldoria(d.eldoria.seed, d.eldoria);
    Random rng(7);
    Vec3 p;
    REQUIRE(w.layout.pointNearModel("vila_ana", "vd_tavern_blue", 0, 1.0f, 2.5f, rng, p));
    const Placement* taverna = nullptr;
    for (const Placement& i : w.layout.instancias) {
        if (i.modelo == "vd_tavern_blue") taverna = &i;
    }
    REQUIRE(taverna);
    CHECK(distanceXZ(p, taverna->pos) < 12.0f);
    CHECK(w.layout.isFree(p, 0.8f));
    CHECK_FALSE(w.layout.pointNearModel("vila_ana", "modelo_que_nao_existe", 0, 1.0f, 2.0f, rng, p));
}
