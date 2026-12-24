// Árvore de habilidades (#149): dados, pontos por nível, requisitos, efeito das passivas e save.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>

#include "ability/AbilitySystem.hpp"
#include "ability/AbilityView.hpp"
#include "ability/SkillTree.hpp"
#include "save/SaveGame.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
const GameData& dados() {
    static GameData d;
    static const bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

struct Cena {
    World w{1};
    CombatSystem c;
    AbilitySystem h;
    EntityId id = kInvalidEntity;
    Cena(const std::string& raca, const std::string& classe, int nivel) {
        w.setData(&dados());
        id = w.spawnCharacter("J", raca, EntityKind::Player, {0, 0, 0}, 0.0f, "", classe);
        p().progresso.nivel = nivel;
    }
    Entity& p() { return *w.get(id); }
    SkillUpgrade sobe(const std::string& hab, int vezes = 1) {
        SkillUpgrade r = SkillUpgrade::Ok;
        for (int i = 0; i < vezes && r == SkillUpgrade::Ok; ++i) r = SkillTree::upgrade(dados(), p(), hab);
        return r;
    }
    int grau(const std::string& hab) { return SkillTree::grade(dados(), p(), hab); }
    int livres() { return SkillTree::freePoints(dados(), p()); }
    float vidaMax() {
        return computeStats(*dados().racas.find(p().racaId), classTraits(dados(), p()), p().progresso, dados().progressao).vidaMax;
    }
};
} // namespace

TEST_CASE("Toda classe tem árvore com as quatro ativas e dois ramos de passivas") {
    const GameData& d = dados();
    REQUIRE(d.arvores.all().size() == d.classes.all().size());
    for (const ClassDef& c : d.classes.all()) {
        CAPTURE(c.id);
        const SkillTreeDef* t = d.arvores.find(c.id);
        REQUIRE(t);
        CHECK(t->ramos.size() == 2);
        int ativas = 0;
        int graus = 0;
        std::set<int> ramos;
        for (const SkillNode& n : t->nos) {
            const AbilityDef* a = d.habilidades.find(n.habilidade);
            REQUIRE(a);
            CAPTURE(a->id);
            if (a->tipo == AbilityKind::Ativa) {
                ++ativas;
                continue;
            }
            ramos.insert(n.ramo);
            graus += n.graus;
            CHECK_FALSE(a->descricao.empty());
            // Todo grau muda algo que o jogador consegue ler.
            for (int g = 1; g <= n.graus; ++g) {
                AbilityDef x = *a;
                AbilityDef y = *a;
                x.efeito = effectAtGrade(a->efeito, g - 1);
                y.efeito = effectAtGrade(a->efeito, g);
                CHECK(abilityLines(x, d.habilidades.regras(), d.combate, 1) != abilityLines(y, d.habilidades.regras(), d.combate, 1));
            }
        }
        CHECK(ativas == 4);
        CHECK(ramos.size() == 2);
        // Os pontos do nível máximo não compram tudo: é preciso escolher.
        CHECK(graus > d.arvores.pontosGanhos(d.progressao.nivelMaximo()));
    }
}

TEST_CASE("Em todo nível há uma passiva para evoluir, em qualquer raça e classe") {
    const GameData& d = dados();
    for (const RaceDef& r : d.racas.all()) {
        for (const ClassDef* c : d.classes.forRace(r.id)) {
            CAPTURE(r.id);
            CAPTURE(c->id);
            Cena s(r.id, c->id, 1);
            CHECK(s.livres() == 0);
            for (int nivel = 2; nivel <= d.progressao.nivelMaximo(); ++nivel) {
                CAPTURE(nivel);
                s.p().progresso.nivel = nivel;
                REQUIRE(s.livres() == 1);
                bool subiu = false;
                for (const SkillNode& n : d.arvores.find(c->id)->nos) {
                    if (s.sobe(n.habilidade) == SkillUpgrade::Ok) {
                        subiu = true;
                        break;
                    }
                }
                CHECK(subiu);
                CHECK(s.livres() == 0);
            }
            // Mesmo gastando tudo, a árvore ajuda sem virar outro personagem.
            const AbilityMods m = SkillTree::mods(d, s.p());
            CHECK(m.multDano <= 1.25f);
            CHECK(m.multHabilidade <= 1.55f);
            CHECK(m.reducaoDano <= 0.15f);
            CHECK(m.multCusto >= 0.7f);
            CHECK(m.multRecarga >= 0.75f);
        }
    }
}

TEST_CASE("Evoluir respeita pontos, nível, requisito e grau máximo") {
    Cena s("humano", "guerreiro", 1);
    CHECK(s.sobe("fio_afiado") == SkillUpgrade::SemPontos);
    s.p().progresso.nivel = 3;
    CHECK(s.sobe("corte_giratorio") == SkillUpgrade::Inexistente);  // ativa
    CHECK(s.sobe("adaptacao") == SkillUpgrade::Inexistente);        // da raça
    CHECK(s.sobe("foco_arcano") == SkillUpgrade::Inexistente);      // de outra classe
    CHECK(s.sobe("olhar_carrasco") == SkillUpgrade::Nivel);
    CHECK(s.sobe("fio_afiado") == SkillUpgrade::Ok);
    CHECK(s.livres() == 1);
    s.p().progresso.nivel = 10;
    CHECK(s.sobe("olhar_carrasco") == SkillUpgrade::Requisito);  // pede dois graus
    CHECK(s.sobe("fio_afiado") == SkillUpgrade::Ok);
    CHECK(s.sobe("olhar_carrasco") == SkillUpgrade::Ok);
    CHECK(s.sobe("fio_afiado", 3) == SkillUpgrade::Ok);
    CHECK(s.sobe("fio_afiado") == SkillUpgrade::Maximo);
    CHECK(s.grau("fio_afiado") == 5);
    CHECK(s.livres() == 3);

    CHECK(SkillTree::reset(dados(), s.p()));
    CHECK_FALSE(SkillTree::reset(dados(), s.p()));
    CHECK(s.livres() == 9);
    CHECK(s.grau("fio_afiado") == 0);
}

TEST_CASE("Passivas evoluídas têm efeito no jogo") {
    const GameData& d = dados();
    SUBCASE("dano, crítico e redução") {
        Cena s("elfo", "guerreiro", 30);
        s.sobe("fio_afiado", 5);
        s.sobe("olhar_carrasco", 2);
        s.sobe("corpo_calejado", 2);
        s.sobe("guarda_firme", 5);
        s.h.update(s.w, 0.01f);
        CHECK(s.p().combate.multDanoHabil == doctest::Approx(std::pow(1.015f, 5.0f)));
        CHECK(s.p().combate.criticoHabil == doctest::Approx(0.03f));
        CHECK(s.p().combate.reducaoDano == doctest::Approx(1.0f - std::pow(0.99f, 5.0f)));
        SkillTree::reset(d, s.p());
        s.h.update(s.w, 0.01f);
        CHECK(s.p().combate.multDanoHabil == doctest::Approx(1.0f));
        CHECK(s.p().combate.criticoHabil == doctest::Approx(0.0f));
    }
    SUBCASE("crítico da árvore vale sem equipamento") {
        Cena s("humano", "guerreiro", 1);
        const EntityId alvo = s.w.spawnCharacter("Alvo", "humano", EntityKind::Npc, {0, 0, 1.5f}, 0.0f);
        const float base = s.c.computeDamage(s.w, s.p(), *s.w.get(alvo), nullptr);
        s.p().combate.criticoHabil = 1.0f;
        CHECK(s.c.computeDamage(s.w, s.p(), *s.w.get(alvo), nullptr) ==
              doctest::Approx(base * d.combate.regras.criticoMult).epsilon(0.01));
    }
    SUBCASE("vida e energia máximas na ficha") {
        Cena s("humano", "guerreiro", 6);
        const float antes = s.vidaMax();
        s.sobe("corpo_calejado", 5);
        CHECK(s.vidaMax() == doctest::Approx(antes + 40.0f));
    }
    SUBCASE("custo, recarga e dano das habilidades") {
        const auto usa = [&](bool evoluido, float& gasto, float& recarga, float& dano) {
            Cena s("elfo", "mago", 30);
            const EntityId alvo = s.w.spawnCharacter("Alvo", "humano", EntityKind::Npc, {0, 0, 1.5f}, 0.0f);
            Entity& a = *s.w.get(alvo);
            a.mobId = "teste";
            a.stats.vida = a.stats.vidaMax = 5000.0f;
            if (evoluido) {
                REQUIRE(s.sobe("foco_arcano", 5) == SkillUpgrade::Ok);
                REQUIRE(s.sobe("verbo_curto", 5) == SkillUpgrade::Ok);
                REQUIRE(s.sobe("reserva_mana", 2) == SkillUpgrade::Ok);
                REQUIRE(s.sobe("mare_mana", 2) == SkillUpgrade::Ok);
                REQUIRE(s.sobe("economia_runica", 5) == SkillUpgrade::Ok);
            }
            Entity& p = s.p();
            p.stats.energia = p.stats.energiaMax = 200.0f;
            REQUIRE(s.h.use(s.w, s.c, s.id, "nova_arcana") == AbilityResult::Ok);
            gasto = 200.0f - p.stats.energia;
            recarga = AbilitySystem::cooldown(p, "nova_arcana");
            dano = 5000.0f - s.w.get(alvo)->stats.vida;
        };
        float g0, r0, d0, g1, r1, d1;
        usa(false, g0, r0, d0);
        usa(true, g1, r1, d1);
        CHECK(g1 == doctest::Approx(g0 * std::pow(0.97f, 5.0f)).epsilon(0.01));
        CHECK(r1 == doctest::Approx(r0 * std::pow(0.98f, 5.0f)).epsilon(0.01));
        CHECK(d1 == doctest::Approx(d0 * std::pow(1.03f, 5.0f)).epsilon(0.01));
    }
}

TEST_CASE("Graus vão e voltam no save; save antigo recebe os pontos dos níveis que já tem") {
    const GameData& d = dados();
    Cena s("robo", "blindado", 10);
    REQUIRE(s.sobe("chapa_dupla", 3) == SkillUpgrade::Ok);
    REQUIRE(s.sobe("punho_hidraulico") == SkillUpgrade::Ok);
    const Json j = saveToJson(captureSave(s.w, nullptr));
    CHECK(j["progressao"]["habilidades"]["graus"]["chapa_dupla"] == 3);
    World w2(1);
    w2.setData(&d);
    applySave(w2, saveFromJson(j), nullptr);
    CHECK(SkillTree::grades(d, *w2.player()) == SkillGrades{{"chapa_dupla", 3}, {"punho_hidraulico", 1}});
    CHECK(SkillTree::freePoints(d, *w2.player()) == 5);
    CHECK(w2.player()->stats.vidaMax == doctest::Approx(s.vidaMax()));

    Json sem = j;
    sem["progressao"].erase("habilidades");
    applySave(w2, saveFromJson(sem), nullptr);
    CHECK(SkillTree::freePoints(d, *w2.player()) == 9);

    // Valor estranho no arquivo não derruba o carregamento.
    Json ruim = j;
    ruim["progressao"]["habilidades"]["graus"] = Json{{"chapa_dupla", "três"}, {"punho_hidraulico", -4}, {"nao_existe", 2}};
    applySave(w2, saveFromJson(ruim), nullptr);
    CHECK(SkillTree::grades(d, *w2.player()).empty());
}

TEST_CASE("Graus que não valem mais são ignorados e devolvem os pontos") {
    const GameData& d = dados();
    Cena s("humano", "mago", 6);
    // De outra classe, acima do máximo, sem o requisito e além dos pontos.
    s.p().progresso.grausHabilidades = {{"fio_afiado", 5}, {"foco_arcano", 99}, {"mare_mana", 1}, {"verbo_curto", 5}};
    CHECK(SkillTree::grades(d, s.p()) == SkillGrades{{"foco_arcano", 5}});
    CHECK(s.livres() == 0);
    s.p().progresso.nivel = 8;
    CHECK(SkillTree::grades(d, s.p()) == SkillGrades{{"foco_arcano", 5}, {"verbo_curto", 2}});
    s.p().classeId = "guerreiro";
    CHECK(SkillTree::grades(d, s.p()) == SkillGrades{{"fio_afiado", 5}});
    CHECK(s.livres() == 2);
}

TEST_CASE("Árvore com erro é recusada") {
    const GameData& d = dados();
    SkillTreeDatabase t;
    std::string err;
    CHECK_FALSE(t.loadFromJson(Json::parse(R"({"arvores":[{"classe":"mago","nos":[{"habilidade":"a"},{"habilidade":"a"}]}]})"), &err));
    CHECK(err.find("repetida") != std::string::npos);
    CHECK_FALSE(t.loadFromJson(Json::parse(R"({"arvores":[{"nos":[]}]})"), &err));

    REQUIRE(t.loadFromJson(Json::parse(R"({"arvores":[{"classe":"mago","ramos":["A"],"nos":[
        {"habilidade":"verbo_curto","requer":["foco_arcano"]},
        {"habilidade":"foco_arcano","ramo":3},
        {"habilidade":"chama_runica","graus":2},
        {"habilidade":"fio_afiado"}]}]})"), &err));
    std::vector<std::string> erros;
    CHECK_FALSE(t.validate(d.classes, d.habilidades, &erros));
    const auto tem = [&](const char* parte) {
        return std::any_of(erros.begin(), erros.end(), [&](const std::string& e) { return e.find(parte) != std::string::npos; });
    };
    CHECK(tem("classe sem árvore: guerreiro"));
    CHECK(tem("não vem antes dela"));
    CHECK(tem("ramo que não existe"));
    CHECK(tem("não tem graus nem requisitos"));
    CHECK(tem("'fio_afiado' não é uma habilidade de mago"));
    CHECK(tem("'reserva_mana' ficou fora da árvore de mago"));
}
