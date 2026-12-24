#include <doctest/doctest.h>

#include "ability/AbilitySystem.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}

// Jogador da raça pedida na origem olhando para +Z, com um androide hostil à frente.
struct Cena {
    World w{1};
    CombatSystem c;
    AbilitySystem h;
    EntityId p = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    explicit Cena(const std::string& raca, int nivel = 1, float distAlvo = 1.5f) {
        w.setData(&dados());
        p = w.spawnCharacter("J", raca, EntityKind::Player, {0, 0, 0}, 0.0f);
        w.get(p)->progresso.nivel = nivel;
        // Androide é hostil ao humano; para as outras raças vale o mob (sempre hostil).
        alvo = w.spawnCharacter("Alvo", "humano", EntityKind::Npc, {0, 0, distAlvo}, kPi);
        w.get(alvo)->mobId = "teste";
        w.get(alvo)->stats.vida = w.get(alvo)->stats.vidaMax = 1000.0f;
        h.update(w, 0.0f);
    }
    Entity& jog() { return *w.get(p); }
    Entity& inim() { return *w.get(alvo); }
    void passo(float s) {
        for (int i = 0; i < static_cast<int>(s * 60.0f); ++i) {
            h.update(w, 1.0f / 60.0f);
            c.update(w, 1.0f / 60.0f);
            w.update(1.0f / 60.0f);
        }
    }
};
} // namespace

TEST_CASE("habilidades.json: 7 raças com passiva e ativas liberadas por nível") {
    const AbilityDatabase& db = dados().habilidades;
    REQUIRE(dados().racas.all().size() == 7);
    for (const RaceDef& r : dados().racas.all()) {
        INFO("raça " << r.id);
        const auto todas = db.forRace(r.id);
        CHECK(todas.size() >= 3);
        int passivas = 0;
        for (const AbilityDef* a : todas) {
            CHECK_FALSE(a->nome.empty());
            CHECK_FALSE(a->descricao.empty());
            if (a->tipo == AbilityKind::Passiva) ++passivas;
            else CHECK(a->recarga > 0.0f);
        }
        CHECK(passivas >= 1);
        const auto ativas = db.actives(r.id);
        CHECK(ativas.size() >= 2);
        CHECK(static_cast<int>(ativas.size()) <= db.regras().teclas);
        // Há algo para liberar subindo de nível.
        CHECK_FALSE(db.unlockedBetween(r.id, 1, 30).empty());
    }
}

TEST_CASE("Habilidade inválida no JSON é recusada") {
    AbilityDatabase d;
    std::string err;
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"habilidades":[{"id":"x","raca":"elfo","tipo":"magica"}]})"), &err));
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"habilidades":[{"id":"x","raca":"elfo"},{"id":"x","raca":"elfo"}]})"), &err));
    CHECK(d.loadFromJson(Json::parse(R"({"habilidades":[{"id":"x","raca":"elfo","recarga":2}]})"), &err));
}

TEST_CASE("Custo, recarga, nível e energia são respeitados") {
    Cena s("elfo");
    Entity& p = s.jog();
    const AbilityDef* rajada = dados().habilidades.find("rajada_runica");
    REQUIRE(rajada != nullptr);
    const float e0 = p.stats.energia;
    const float v0 = s.inim().stats.vida;
    CHECK(s.h.useSlot(s.w, s.c, s.p, 0) == AbilityResult::Ok);
    CHECK(p.stats.energia == doctest::Approx(e0 - rajada->custo));
    CHECK(s.inim().stats.vida < v0);
    CHECK(p.habilidades.usos == 1);
    // Em recarga não sai de novo.
    CHECK(s.h.useSlot(s.w, s.c, s.p, 0) == AbilityResult::Recarga);
    s.passo(rajada->recarga + 0.1f);
    CHECK(AbilitySystem::cooldown(p, rajada->id) == 0.0f);
    // Sem energia.
    p.stats.energia = 0.0f;
    CHECK(s.h.useSlot(s.w, s.c, s.p, 0) == AbilityResult::SemEnergia);
    // Passo Feérico libera só no nível 3; passiva não se usa.
    p.stats.energia = p.stats.energiaMax;
    CHECK(s.h.use(s.w, s.c, s.p, "passo_feerico") == AbilityResult::Bloqueada);
    CHECK(s.h.use(s.w, s.c, s.p, "sintonia_arcana") == AbilityResult::Passiva);
    CHECK(s.h.use(s.w, s.c, s.p, "investida") == AbilityResult::Inexistente);  // de outra raça
    p.progresso.nivel = 3;
    CHECK(s.h.use(s.w, s.c, s.p, "passo_feerico") == AbilityResult::Ok);
    CHECK(p.combate.multVelocidade > 1.0f);
}

TEST_CASE("Rajada rúnica respeita alcance e cone") {
    Cena longe("elfo", 1, 20.0f);
    const float v0 = longe.inim().stats.vida;
    CHECK(longe.h.useSlot(longe.w, longe.c, longe.p, 0) == AbilityResult::Ok);
    CHECK(longe.inim().stats.vida == v0);  // fora do alcance
    Cena atras("elfo", 1, -3.0f);
    CHECK(atras.h.useSlot(atras.w, atras.c, atras.p, 0) == AbilityResult::Ok);
    CHECK(atras.inim().stats.vida == atras.inim().stats.vidaMax);  // fora do cone
}

TEST_CASE("Armadura Reforçada e passiva do anão reduzem o dano recebido") {
    Cena s("anao");
    Entity& p = s.jog();
    const float base = s.c.computeDamage(s.w, s.inim(), p);
    CHECK(p.combate.reducaoDano == doctest::Approx(0.10f));  // Pele de Forja
    CHECK(s.h.use(s.w, s.c, s.p, "armadura_reforcada") == AbilityResult::Ok);
    const float comArmadura = s.c.computeDamage(s.w, s.inim(), p);
    CHECK(comArmadura == doctest::Approx(base / 0.9f * 0.9f * 0.6f).epsilon(0.01));
    s.passo(6.2f);  // acabou a duração
    CHECK(AbilitySystem::buffLeft(p, "armadura_reforcada") == 0.0f);
    CHECK(s.c.computeDamage(s.w, s.inim(), p) == doctest::Approx(base));
}

TEST_CASE("Fase de Luz deixa a IA holográfica invulnerável por instantes") {
    Cena s("ia_holografica");
    Entity& p = s.jog();
    CHECK(s.h.use(s.w, s.c, s.p, "fase_luz") == AbilityResult::Ok);
    const float v = p.stats.vida;
    s.c.applyDamage(s.w, p, 50.0f, s.alvo);
    CHECK(p.stats.vida == v);
    s.passo(2.1f);
    CHECK_FALSE(p.combate.invulneravel);
    s.c.applyDamage(s.w, p, 50.0f, s.alvo);
    CHECK(p.stats.vida < v);
}

TEST_CASE("Análise de alvo marca e o alvo marcado leva mais dano") {
    Cena s("androide");
    const float base = s.c.computeDamage(s.w, s.jog(), s.inim());
    CHECK(s.h.use(s.w, s.c, s.p, "analise_alvo") == AbilityResult::Ok);
    CHECK(s.inim().combate.marca > 0.0f);
    CHECK(s.c.computeDamage(s.w, s.jog(), s.inim()) == doctest::Approx(base * 1.3f));
    s.passo(8.2f);
    CHECK(s.inim().combate.marca == 0.0f);
}

TEST_CASE("Investida do orc avança, fere e atordoa") {
    Cena s("orc", 1, 2.5f);
    const float v0 = s.inim().stats.vida;
    CHECK(s.h.use(s.w, s.c, s.p, "investida") == AbilityResult::Ok);
    CHECK(s.jog().vel.z > 5.0f);
    CHECK(s.inim().stats.vida < v0);
    CHECK(s.inim().combate.atordoado > 0.0f);
    // Sangue Quente: +10% no dano causado.
    CHECK(s.jog().combate.multDanoHabil == doctest::Approx(1.05f));
}

TEST_CASE("Adaptação humana dá bônus de XP; dano escala com o nível") {
    const AbilityDatabase& db = dados().habilidades;
    CHECK(db.passives("humano", 1).multXp > 1.0f);
    CHECK(db.passives("elfo", 1).multXp == 1.0f);
    Cena n1("humano", 1);
    Cena n10("humano", 10);
    n1.h.useSlot(n1.w, n1.c, n1.p, 0);
    n10.h.useSlot(n10.w, n10.c, n10.p, 0);
    const float d1 = n1.inim().stats.vidaMax - n1.inim().stats.vida;
    const float d10 = n10.inim().stats.vidaMax - n10.inim().stats.vida;
    CHECK(d10 > d1);
}
