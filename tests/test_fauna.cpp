#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <set>

#include "combat/CombatSystem.hpp"
#include "fauna/FaunaSystem.hpp"
#include "mob/MobSystem.hpp"
#include "mount/Mount.hpp"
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

// Cada distrito de Eldoria vira uma faixa larga de chão livre, longe das outras.
Vec3 pontoDistrito(const std::string& distrito, Random& r) {
    static const std::map<std::string, float> base{{"clareira_portal", 0.0f},      {"floresta_ancestral", 1000.0f},
                                                   {"vila_ana", 2000.0f},          {"estepe_orc", 3000.0f},
                                                   {"ruinas_elficas", 4000.0f}};
    const auto it = base.find(distrito);
    const float b = it == base.end() ? 9000.0f : it->second;
    return {b + r.range(-60.0f, 60.0f), 0.0f, r.range(-60.0f, 60.0f)};
}

struct Cena {
    World world{7};
    NpcSystem npcs{7};
    CombatSystem combat;
    MobSystem mobs{7};
    FaunaSystem fauna{7};
    int isca = 0;
    EntityId jogador = kInvalidEntity;

    explicit Cena(const FaunaDatabase* db = nullptr) {
        world.setData(&data());
        npcs.setCombat(&combat);
        mobs.setData(&data().mobs, &data().drops);
        mobs.setPointFn(pontoDistrito);
        fauna.setData(db ? db : &data().fauna, &data().mobs);
        fauna.setPointFn(pontoDistrito);
        fauna.setCombat(&combat);
        fauna.setItemCountFn([this](const std::string&) { return isca; });
    }

    EntityId spawnJogador(const Vec3& pos = {0, 0, 0}) {
        jogador = world.spawnCharacter("J", "humano", EntityKind::Player, pos);
        return jogador;
    }

    const FaunaSpec& spec(const std::string& id) {
        const FaunaSpec* s = fauna.ciclo().luas.empty() ? nullptr : data().fauna.find(id);
        REQUIRE(s);
        return *s;
    }

    EntityId nasce(const std::string& id, const Vec3& pos) {
        return fauna.spawn(world, npcs, mobs, spec(id), pos);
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
            fauna.update(world, npcs, mobs, dt);
        }
    }

    float dist(EntityId a, EntityId b) const { return distanceXZ(world.get(a)->pos, world.get(b)->pos); }
};

// Banco mínimo para testar comportamentos que a fauna do jogo não usa (hostil).
FaunaDatabase bancoHostil(MobDatabase& mobs) {
    const Json j = Json::parse(R"({
      "regras": {},
      "ciclo_lunar": { "duracao": 100, "luas": [ { "id": "a", "indice": 0 }, { "id": "b", "indice": 1 } ] },
      "especies": [ {
        "id": "fera_teste", "nome": "Fera", "raca": "orc", "nivel": 3, "vida": 80, "dano": 1.0, "arma": "garras_ferrugem",
        "velocidade": 4.0,
        "fauna": { "comportamento": "hostil", "alerta": 12, "perseguir": 40,
                   "habitats": [ { "distrito": "estepe_orc", "max": 2, "respawn": 5 } ] } } ]
    })");
    FaunaDatabase db;
    std::string err;
    REQUIRE_MESSAGE(db.loadFromJson(j, mobs, &err), err);
    return db;
}
} // namespace

TEST_CASE("fauna.json: 6+ espécies, as 5 regiões de Eldoria e referências válidas") {
    const GameData& d = data();
    REQUIRE(d.fauna.size() >= 6);
    std::set<std::string> regioes;
    for (const FaunaSpec& s : d.fauna.all()) {
        const MobDef* m = d.mobs.find(s.id);
        REQUIRE_MESSAGE(m, s.id);
        CHECK(m->fauna);
        CHECK_FALSE(m->descricao.empty());
        CHECK_FALSE(s.habito.empty());
        CHECK(d.drops.find(m->drops) != nullptr);
        for (const FaunaHabitat& h : s.habitats) {
            regioes.insert(h.distrito);
            CHECK_MESSAGE(d.eldoria.cidade.findDistrict(h.distrito), s.id << " em " << h.distrito);
            CHECK(h.max >= 1);
        }
        CHECK(std::ifstream(d.assetsDir + "/" + m->modelo).good());
    }
    for (const char* r : {"clareira_portal", "floresta_ancestral", "vila_ana", "estepe_orc", "ruinas_elficas"}) {
        CHECK_MESSAGE(regioes.count(r), r);
    }
    // a fauna não entra na lista de mobs hostis de mobs.json
    for (const MobDef& m : d.mobs.all()) CHECK_FALSE(m.fauna);
    CHECK(d.mobs.find("cervo_de_luz") != nullptr);
}

TEST_CASE("fauna: comportamentos variados, 2+ espécies noturnas e 1+ domável que libera montaria") {
    const GameData& d = data();
    std::set<FaunaBehavior> comp;
    int noturnas = 0;
    int domaveis = 0;
    for (const FaunaSpec& s : d.fauna.all()) {
        comp.insert(s.comportamento);
        if (s.noturna()) {
            ++noturnas;
            for (const std::string& l : s.luas) CHECK_MESSAGE(d.fauna.ciclo().find(l), s.id << ": lua " << l);
        }
        if (s.doma.ativa) {
            ++domaveis;
            const MountDef* m = d.montarias.find(s.doma.montaria);
            REQUIRE(m);
            CHECK(m->exigeDoma);
            CHECK(d.itens.find(s.doma.isca) != nullptr);
        }
    }
    CHECK(comp.count(FaunaBehavior::Pacifico));
    CHECK(comp.count(FaunaBehavior::Neutro));
    CHECK(comp.count(FaunaBehavior::Territorial));
    CHECK(noturnas >= 2);
    CHECK(domaveis >= 1);
}

TEST_CASE("ciclo lunar: uma lua por vez, na ordem, e volta ao começo") {
    const LunarCycle& c = data().fauna.ciclo();
    REQUIRE(c.luas.size() == 7);
    CHECK(c.indiceEm(0.0f) == 0);
    CHECK(c.indiceEm(c.duracao - 0.1f) == 0);
    CHECK(c.indiceEm(c.duracao + 0.1f) == 1);
    CHECK(c.indiceEm(c.duracao * 7.0f + 1.0f) == 0);
    CHECK(c.restanteEm(10.0f) == doctest::Approx(c.duracao - 10.0f));
}

TEST_CASE("montaria que exige doma só libera depois de domada") {
    const MountDatabase& m = data().montarias;
    const MountDef* u = m.find("unicornio_lunar");
    REQUIRE(u);
    auto tem = [&](const std::set<std::string>* dom) {
        for (const MountDef* x : m.unlocked(99, "humano", dom)) {
            if (x->id == "unicornio_lunar") return true;
        }
        return false;
    };
    CHECK_FALSE(tem(nullptr));
    const std::set<std::string> vazio;
    CHECK_FALSE(tem(&vazio));
    const std::set<std::string> domadas{"unicornio_lunar"};
    CHECK(tem(&domadas));
    // sem o nível, continua bloqueada mesmo domada
    CHECK(m.unlocked(1, "humano", &domadas).size() < m.unlocked(99, "humano", &domadas).size());
}

TEST_CASE("população: nasce por habitat respeitando max, lua e distância do jogador") {
    Cena c;
    c.spawnJogador({0, 0, 0});
    c.fauna.setRealm("eldoria");
    c.fauna.setTime(0.0f);  // Lua Alva: só o unicórnio é noturno aqui
    c.fauna.populate(c.world, c.npcs, c.mobs);
    for (const FaunaSpec& s : data().fauna.all()) {
        for (int h = 0; h < static_cast<int>(s.habitats.size()); ++h) {
            const int n = c.fauna.countInHabitat(s.id, h) + c.fauna.pendingInHabitat(s.id, h);
            if (s.aparece("alva")) CHECK_MESSAGE(n == s.habitats[static_cast<size_t>(h)].max, s.id);
            else CHECK_MESSAGE(n == 0, s.id << " não é desta lua");
        }
    }
    CHECK(c.fauna.count("unicornio_arisco") == 1);
    CHECK(c.fauna.count("raposa_de_duas_caudas") == 0);
    CHECK(c.fauna.count("cervo_espectral") == 0);
    // ninguém nasce em cima do jogador
    for (const FaunaInstance& f : c.fauna.instances()) {
        CHECK(distanceXZ(c.world.get(f.entity)->pos, c.world.player()->pos) >= 20.0f);
    }
    // mundo errado: nada nasce
    Cena nexo;
    nexo.spawnJogador();
    nexo.fauna.setRealm("nexo");
    nexo.fauna.populate(nexo.world, nexo.npcs, nexo.mobs);
    CHECK(nexo.fauna.instances().empty());
}

TEST_CASE("manada: o bando nasce junto e passa de um bicho") {
    Cena c;
    c.spawnJogador();
    c.fauna.setTime(0.0f);
    c.fauna.populate(c.world, c.npcs, c.mobs);
    std::map<int, int> porBando;
    for (const FaunaInstance& f : c.fauna.instances()) {
        if (f.especie == "bisao_da_estepe" && f.bando != 0) ++porBando[f.bando];
    }
    REQUIRE_FALSE(porBando.empty());
    for (const auto& [b, n] : porBando) CHECK(n >= 2);
}

TEST_CASE("pacífico vigia de longe e foge de quem chega perto") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const EntityId cervo = c.nasce("cervo_de_luz", {30, 0, 0});
    c.step(1.0f);
    CHECK(c.fauna.find(cervo)->estado != FaunaState::Fugindo);
    // chega devagar até a zona de alerta
    c.world.get(p)->pos = {12, 0, 0};
    c.step(0.8f);
    CHECK(c.fauna.find(cervo)->estado == FaunaState::Alerta);
    // entra no raio de fuga
    c.world.get(p)->pos = {22, 0, 0};
    c.step(0.3f);
    CHECK(c.fauna.find(cervo)->estado == FaunaState::Fugindo);
    const float antes = c.dist(p, cervo);
    c.step(2.0f);
    CHECK(c.dist(p, cervo) > antes + 4.0f);
    // nunca revida: mesmo ferido, só foge
    c.combat.applyDamage(c.world, *c.world.get(cervo), 1.0f, p);
    c.step(0.3f);
    CHECK(c.fauna.find(cervo)->estado == FaunaState::Fugindo);
    CHECK(c.world.get(p)->stats.vida == doctest::Approx(c.world.get(p)->stats.vidaMax));
}

TEST_CASE("neutro ignora o jogador, mas revida e persegue quando atacado") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const EntityId bisao = c.nasce("bisao_da_estepe", {6, 0, 0});
    c.step(2.0f);
    CHECK(c.fauna.find(bisao)->estado != FaunaState::Atacando);
    CHECK(c.world.get(p)->stats.vida == doctest::Approx(c.world.get(p)->stats.vidaMax));
    c.combat.applyDamage(c.world, *c.world.get(bisao), 1.0f, p);
    c.step(0.2f);
    CHECK(c.fauna.find(bisao)->estado == FaunaState::Atacando);
    c.step(4.0f);
    CHECK(c.world.get(p)->stats.vida < c.world.get(p)->stats.vidaMax);
}

TEST_CASE("manada neutra: ferir um bisão faz o outro da manada defender") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const EntityId a = c.nasce("bisao_da_estepe", {8, 0, 0});
    const EntityId b = c.nasce("bisao_da_estepe", {10, 0, 2});
    c.fauna.find(a)->bando = 9;
    c.fauna.find(b)->bando = 9;
    c.combat.applyDamage(c.world, *c.world.get(a), 1.0f, p);
    c.step(0.2f);
    CHECK(c.fauna.find(b)->estado == FaunaState::Atacando);
}

TEST_CASE("territorial avisa antes de atacar e só vale dentro do território") {
    Cena c;
    const EntityId p = c.spawnJogador({40, 0, 0});
    const EntityId r = c.nasce("raptor_selvagem", {0, 0, 0});
    const FaunaSpec& s = c.spec("raptor_selvagem");
    c.step(1.0f);
    CHECK(c.fauna.find(r)->estado != FaunaState::Aviso);
    CHECK(c.fauna.find(r)->estado != FaunaState::Atacando);
    // entra no território: rosna primeiro
    c.world.get(p)->pos = {s.territorio - 3.0f, 0, 0};
    c.step(0.3f);
    CHECK(c.fauna.find(r)->estado == FaunaState::Aviso);
    CHECK(c.world.get(p)->stats.vida == doctest::Approx(c.world.get(p)->stats.vidaMax));
    // quem sai a tempo não apanha
    c.world.get(p)->pos = {s.territorio * 2.0f, 0, 0};
    c.step(0.5f);
    CHECK(c.fauna.find(r)->estado != FaunaState::Atacando);
    // quem insiste é atacado
    c.world.get(p)->pos = {4, 0, 0};
    c.step(s.aviso + 1.0f);
    CHECK(c.fauna.find(r)->estado == FaunaState::Atacando);
    c.step(3.0f);
    CHECK(c.world.get(p)->stats.vida < c.world.get(p)->stats.vidaMax);
}

TEST_CASE("hostil ataca ao perceber o jogador") {
    MobDatabase mobs;
    FaunaDatabase db = bancoHostil(mobs);
    Cena c(&db);
    c.fauna.setData(&db, &mobs);
    c.mobs.setData(&mobs, &data().drops);
    const EntityId p = c.spawnJogador({0, 0, 0});
    const FaunaSpec* s = db.find("fera_teste");
    REQUIRE(s);
    const EntityId f = c.fauna.spawn(c.world, c.npcs, c.mobs, *s, {30, 0, 0});
    c.step(1.0f);
    CHECK(c.fauna.find(f)->estado != FaunaState::Atacando);
    c.world.get(p)->pos = {20, 0, 0};
    c.step(0.3f);
    CHECK(c.fauna.find(f)->estado == FaunaState::Atacando);
}

TEST_CASE("espécie lunar some quando a lua passa e volta quando ela retorna") {
    Cena c;
    c.spawnJogador({0, 0, 0});
    const FaunaSpec& u = c.spec("unicornio_arisco");
    const LunarCycle& ciclo = data().fauna.ciclo();
    const float duracao = ciclo.duracao;
    c.fauna.setTime(0.0f);  // Lua Alva: unicórnio acorda
    c.fauna.populate(c.world, c.npcs, c.mobs);
    REQUIRE(c.fauna.count(u.id) == 1);
    // vira a lua: ele dorme e some depois da graça ou ao ficar fora da vista
    c.fauna.setTime(duracao - 0.5f);
    c.fauna.populate(c.world, c.npcs, c.mobs);  // só registra a lua atual
    c.step(1.0f);
    const auto eventos = c.fauna.takeLunarEvents();
    REQUIRE(eventos.size() == 1);
    CHECK(eventos[0].lua == 1);
    CHECK(std::find(eventos[0].dormem.begin(), eventos[0].dormem.end(), u.id) != eventos[0].dormem.end());
    CHECK(c.fauna.find(c.fauna.instances().front().entity) != nullptr);
    c.step(data().fauna.regras().graca + 2.0f);
    CHECK(c.fauna.count(u.id) == 0);
    // ninguém nasce de novo até a lua dele voltar
    c.step(60.0f);
    CHECK(c.fauna.count(u.id) == 0);
    c.fauna.setTime(duracao * 6.0f - 0.5f);  // quase na Lua Prata
    c.fauna.populate(c.world, c.npcs, c.mobs);
    c.step(1.0f);
    CHECK(c.fauna.count(u.id) == 1);
    const auto volta = c.fauna.takeLunarEvents();
    REQUIRE_FALSE(volta.empty());
    CHECK(std::find(volta.back().acordam.begin(), volta.back().acordam.end(), u.id) != volta.back().acordam.end());
}

TEST_CASE("abater a fauna rende XP, saque e libera a vaga depois do respawn") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    c.fauna.setTime(0.0f);
    c.fauna.populate(c.world, c.npcs, c.mobs);
    const FaunaSpec& cs = c.spec("carneiro_de_pedra");
    const int antes = c.fauna.countInHabitat(cs.id, 0);
    REQUIRE(antes >= 1);
    EntityId alvo = kInvalidEntity;
    for (const FaunaInstance& f : c.fauna.instances()) {
        if (f.especie == cs.id) alvo = f.entity;
    }
    REQUIRE(alvo != kInvalidEntity);
    c.combat.applyDamage(c.world, *c.world.get(alvo), 9999.0f, p);
    c.step(0.1f);
    const auto premios = c.mobs.takeRewards();
    REQUIRE(premios.size() == 1);
    CHECK(premios[0].mob == cs.id);
    CHECK(premios[0].xp > 0);
    // o saque vem da tabela da espécie (a chance 0.9 da lã com várias tentativas)
    const DropTable* t = data().drops.find("carneiro_de_pedra");
    REQUIRE(t);
    for (const DropRoll& r : premios[0].itens) {
        CHECK(std::any_of(t->itens.begin(), t->itens.end(), [&](const DropEntry& e) { return e.item == r.item; }));
    }
    // corpo some, vaga abre e renasce longe do jogador
    c.step(data().mobs.regras().tempoCorpo + 1.0f);
    CHECK(c.fauna.countInHabitat(cs.id, 0) == antes - 1);
    c.step(cs.habitats[0].respawn + 3.0f);
    CHECK(c.fauna.countInHabitat(cs.id, 0) == antes);
    CHECK(c.fauna.countInHabitat(cs.id, 0) <= cs.habitats[0].max);
}

TEST_CASE("doma: precisa de nível e isca, ficar calmo perto do bicho e libera a montaria") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const FaunaSpec& u = c.spec("unicornio_arisco");
    const EntityId uni = c.nasce(u.id, {3, 0, 0});
    // sem isca ou sem nível, nada de doma
    c.isca = 0;
    CHECK(c.fauna.canTame(c.world, uni, 10) == TameReason::SemIsca);
    c.isca = 1;
    CHECK(c.fauna.canTame(c.world, uni, 1) == TameReason::NivelBaixo);
    CHECK(c.fauna.canTame(c.world, uni, u.doma.nivelMin) == TameReason::Ok);
    CHECK(c.fauna.tameTarget(c.world) == uni);
    // pacífico demais: bicho sem doma não é alvo
    const EntityId cervo = c.nasce("cervo_de_luz", {2, 0, 2});
    CHECK(c.fauna.canTame(c.world, cervo, 99) == TameReason::NaoDomavel);
    CHECK(c.fauna.tameTarget(c.world) == uni);
    c.world.remove(cervo);
    // começa e fica quieto até o fim
    REQUIRE(c.fauna.startTame(c.world, uni, u.doma.nivelMin));
    CHECK(c.fauna.tame().ativa);
    c.step(u.doma.tempo * 0.5f);
    CHECK(c.fauna.tame().progresso > 0.3f);
    CHECK(c.fauna.tame().progresso < 0.8f);
    c.step(u.doma.tempo * 0.7f);
    const auto eventos = c.fauna.takeTameEvents();
    REQUIRE(eventos.size() == 2);
    CHECK(eventos[0].tipo == TameEventType::Iniciou);
    CHECK(eventos[1].tipo == TameEventType::Sucesso);
    CHECK(eventos[1].montaria == "unicornio_lunar");
    CHECK(eventos[1].isca == u.doma.isca);
    CHECK_FALSE(c.fauna.tame().ativa);
    // a criatura se junta ao jogador: some do mundo sem renascer como morta
    c.step(3.0f);
    CHECK(c.world.get(uni) == nullptr);
    (void)p;
}

TEST_CASE("doma falha se o jogador corre, ataca ou se afasta") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const FaunaSpec& u = c.spec("unicornio_arisco");
    c.isca = 1;
    {
        const EntityId uni = c.nasce(u.id, {3, 0, 0});
        REQUIRE(c.fauna.startTame(c.world, uni, 10));
        c.step(1.0f);
        // passo apressado em volta do bicho (sem se afastar): ele perde a confiança
        for (int i = 0; i < 360 && c.fauna.tame().ativa; ++i) {
            const Vec3 radial = c.world.get(uni)->pos - c.world.get(p)->pos;
            MoveInput in;
            in.direcao = normalizeXZ(Vec3{-radial.z, 0.0f, radial.x});  // tangente: roda em torno dele
            in.correr = true;
            c.world.setInput(p, in);
            c.step(1.0f / 60.0f);
        }
        c.world.setInput(p, MoveInput{});
        CHECK_FALSE(c.fauna.tame().ativa);
        const auto ev = c.fauna.takeTameEvents();
        REQUIRE_FALSE(ev.empty());
        CHECK(ev.back().tipo == TameEventType::Falhou);
        CHECK(ev.back().motivo == TameFail::Assustou);
        c.step(0.2f);
        CHECK(c.fauna.find(uni)->estado == FaunaState::Fugindo);
        CHECK(c.fauna.canTame(c.world, uni, 10) != TameReason::Ok);  // recarga depois do susto
        c.world.remove(uni);
    }
    c.step(0.1f);
    {
        const EntityId uni = c.nasce(u.id, {3, 0, 0});
        REQUIRE(c.fauna.startTame(c.world, uni, 10));
        c.step(1.0f);
        c.world.get(p)->combate.golpes++;  // bateu em alguém
        c.step(0.1f);
        const auto ev = c.fauna.takeTameEvents();
        REQUIRE_FALSE(ev.empty());
        CHECK(ev.back().tipo == TameEventType::Falhou);
        CHECK(ev.back().motivo == TameFail::Atacou);
    }
}

TEST_CASE("isca amansa: com ela e passo lento o unicórnio deixa chegar perto; sem ela, foge de longe") {
    Cena c;
    const EntityId p = c.spawnJogador({0, 0, 0});
    const EntityId uni = c.nasce("unicornio_arisco", {18, 0, 0});
    const FaunaSpec& u = c.spec("unicornio_arisco");
    c.isca = 0;
    CHECK(c.fauna.fugaEfetiva(c.world, *c.fauna.find(uni)) == doctest::Approx(u.fuga));
    c.isca = 1;
    CHECK(c.fauna.fugaEfetiva(c.world, *c.fauna.find(uni)) == doctest::Approx(u.doma.fugaComIsca));
    // correndo, a isca não ajuda
    c.world.get(p)->correndo = true;
    c.world.get(p)->velocidadeAtual = 7.0f;
    CHECK(c.fauna.fugaEfetiva(c.world, *c.fauna.find(uni)) > u.fuga);
}

TEST_CASE("fauna nunca vira dono do corpo dos NPCs: o NpcSystem não manda no bicho") {
    Cena c;
    c.spawnJogador({0, 0, 0});
    const EntityId cervo = c.nasce("cervo_de_luz", {5, 0, 0});
    const NpcState* s = c.npcs.find(cervo);
    REQUIRE(s);
    CHECK(s->def.externo);
    CHECK(s->def.mob);
    CHECK_FALSE(s->emCombate);
}
