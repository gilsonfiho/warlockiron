// Habilidades por classe (#148): dados, teclas equipadas, uso no jogo e save.
#include <doctest/doctest.h>

#include <algorithm>
#include <set>

#include "ability/AbilitySystem.hpp"
#include "ability/AbilityView.hpp"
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

std::vector<std::string> ids(const std::vector<const AbilityDef*>& v) {
    std::vector<std::string> out;
    for (const AbilityDef* a : v) out.push_back(a ? a->id : "");
    return out;
}
using Ids = std::vector<std::string>;

struct Cena {
    World w{1};
    CombatSystem c;
    AbilitySystem h;
    EntityId p = kInvalidEntity;
    EntityId alvo = kInvalidEntity;
    Cena(const std::string& raca, const std::string& classe, int nivel = 30, float dist = 1.5f) {
        w.setData(&dados());
        p = w.spawnCharacter("J", raca, EntityKind::Player, {0, 0, 0}, 0.0f, "", classe);
        jog().progresso.nivel = nivel;
        alvo = w.spawnCharacter("Alvo", "humano", EntityKind::Npc, {0, 0, dist}, kPi);
        inim().mobId = "teste";
        inim().stats.vida = inim().stats.vidaMax = 5000.0f;
    }
    Entity& jog() { return *w.get(p); }
    Entity& inim() { return *w.get(alvo); }
    Ids teclas() { return ids(AbilitySystem::loadout(w, jog())); }
};
} // namespace

TEST_CASE("Cada classe tem quatro habilidades ativas próprias, liberadas aos poucos") {
    const GameData& d = dados();
    std::set<std::string> nomes;
    for (const ClassDef& c : d.classes.all()) {
        CAPTURE(c.id);
        for (const std::string& raca : c.racas) {
            auto lista = d.habilidades.forClass(raca, c.id);
            // As passivas são da árvore (test_arvore_habilidades.cpp).
            lista.erase(std::remove_if(lista.begin(), lista.end(), [](const AbilityDef* a) { return a->tipo == AbilityKind::Passiva; }),
                        lista.end());
            REQUIRE(lista.size() >= 4);
            CHECK(lista.front()->nivel == 1);  // já começa com uma
            int anterior = 0;
            for (const AbilityDef* a : lista) {
                CAPTURE(a->id);
                CHECK(a->tipo == AbilityKind::Ativa);
                CHECK(a->nivel > anterior);
                anterior = a->nivel;
                CHECK(a->custo > 0.0f);
                CHECK(a->recarga > 0.0f);
                CHECK_FALSE(a->descricao.empty());
                CHECK_FALSE(abilityLines(*a, d.habilidades.regras(), d.combate, 1).empty());
                // Dura menos que a recarga: nenhum bônus fica sempre ligado.
                CHECK(a->efeito.duracao < a->recarga);
            }
        }
        for (const AbilityDef* a : d.habilidades.forClass(c.racas.front(), c.id)) CHECK(nomes.insert(a->nome).second);
    }
    for (const RaceDef& r : d.racas.all()) {
        for (const AbilityDef* a : d.habilidades.forRace(r.id)) CHECK(nomes.insert(a->nome).second);
    }
}

TEST_CASE("Toda habilidade de classe funciona no jogo") {
    const GameData& d = dados();
    for (const ClassDef& c : d.classes.all()) {
        for (const AbilityDef* a : d.habilidades.forClass(c.racas.front(), c.id)) {
            if (a->tipo == AbilityKind::Passiva) continue;
            CAPTURE(a->id);
            Cena s(c.racas.front(), c.id);
            Entity& p = s.jog();
            p.stats.energiaMax = p.stats.energia = 200.0f;
            p.stats.vida = 10.0f;
            const float vida = s.inim().stats.vida;
            CHECK(s.h.use(s.w, s.c, s.p, a->id) == AbilityResult::Ok);
            CHECK(p.stats.energia < 200.0f);
            CHECK(AbilitySystem::cooldown(p, a->id) == doctest::Approx(a->recarga));
            if (a->efeito.dano > 0.0f) CHECK(s.inim().stats.vida < vida);
            if (a->efeito.marca > 0.0f) CHECK(s.inim().combate.marca == doctest::Approx(a->efeito.marca));
            if (a->efeito.temBonus()) CHECK(AbilitySystem::buffLeft(p, a->id) > 0.0f);
            if (a->efeito.cura > 0.0f) CHECK(p.stats.vida > 10.0f);
            for (const AbilityStatus& st : a->efeito.aplica) {
                const EffectDef* e = d.combate.findEffect(st.efeito);
                REQUIRE(e);
                if (e->duracao > 0.0f) CHECK(CombatSystem::hasStatus(s.inim(), st.efeito));
            }
        }
    }
}

TEST_CASE("Habilidade de classe só serve para a própria classe") {
    Cena s("elfo", "mago");
    CHECK(s.h.use(s.w, s.c, s.p, "chama_runica") == AbilityResult::Ok);
    CHECK(s.h.use(s.w, s.c, s.p, "rajada_runica") == AbilityResult::Ok);  // da raça continua
    CHECK(s.h.use(s.w, s.c, s.p, "corte_giratorio") == AbilityResult::Inexistente);
    CHECK(s.h.use(s.w, s.c, s.p, "investida") == AbilityResult::Inexistente);
    s.jog().progresso.nivel = 3;
    CHECK(s.h.use(s.w, s.c, s.p, "veu_mana") == AbilityResult::Bloqueada);  // nível 4
}

TEST_CASE("Teclas padrão: classe escolhida em ordem de nível, sem escolha só as da raça, como antes") {
    Cena mago("elfo", "mago", 1);
    CHECK(mago.teclas() == Ids{"chama_runica", "rajada_runica", "passo_feerico", "veu_mana"});
    Cena antigo("elfo", "", 1);
    REQUIRE_FALSE(antigo.jog().classeEscolhida);
    CHECK(antigo.teclas() == Ids{"rajada_runica", "passo_feerico", "florescer_runico", ""});
    // Mesmo sem escolher, dá para equipar as da classe padrão.
    CHECK(AbilitySystem::equip(antigo.w, antigo.jog(), "tiro_perfurante", 3));
    CHECK(antigo.teclas()[3] == "tiro_perfurante");
}

TEST_CASE("Equipar troca, move e esvazia teclas") {
    Cena s("humano", "guerreiro", 12);
    Entity& p = s.jog();
    const Ids antes = s.teclas();
    CHECK(antes == Ids{"corte_giratorio", "golpe_tatico", "estimulante_sintetico", "postura_ferro"});
    CHECK(p.progresso.habilidadesEquipadas.empty());

    CHECK(AbilitySystem::equip(s.w, p, "golpe_decisivo", 1));
    CHECK(s.teclas() == Ids{"corte_giratorio", "golpe_decisivo", "estimulante_sintetico", "postura_ferro"});
    CHECK(s.h.useSlot(s.w, s.c, s.p, 1) == AbilityResult::Ok);
    CHECK(p.habilidades.ultima == "golpe_decisivo");

    // Já equipada: as duas teclas trocam. A recarga acompanha a habilidade.
    CHECK(AbilitySystem::equip(s.w, p, "golpe_decisivo", 0));
    CHECK(s.teclas() == Ids{"golpe_decisivo", "corte_giratorio", "estimulante_sintetico", "postura_ferro"});
    CHECK(s.h.useSlot(s.w, s.c, s.p, 0) == AbilityResult::Recarga);

    CHECK(AbilitySystem::unequip(s.w, p, 2));
    CHECK_FALSE(AbilitySystem::unequip(s.w, p, 2));
    CHECK(s.teclas()[2].empty());
    CHECK(s.h.useSlot(s.w, s.c, s.p, 2) == AbilityResult::Inexistente);

    // Recusas: passiva, outra classe, tecla inexistente e nível.
    const Ids ficou = s.teclas();
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "adaptacao", 0));
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "chama_runica", 0));
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "item_foco", 0));
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "quebra_guarda", 4));
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "quebra_guarda", -1));
    p.progresso.nivel = 7;
    CHECK_FALSE(AbilitySystem::equip(s.w, p, "quebra_guarda", 2));
    CHECK(s.teclas() == ficou);
}

TEST_CASE("Teclas equipadas vão e voltam no save; save sem a lista usa as padrão") {
    const GameData& d = dados();
    Cena s("robo", "artilheiro", 12);
    REQUIRE(AbilitySystem::equip(s.w, s.jog(), "canhao_plasma", 0));
    REQUIRE(AbilitySystem::unequip(s.w, s.jog(), 2));
    const Ids escolha = s.teclas();
    const Json j = saveToJson(captureSave(s.w, nullptr));
    CHECK(j["progressao"]["habilidades"]["equipadas"].get<Ids>() == escolha);
    SaveData lido = saveFromJson(j);
    CHECK_FALSE(normalizeSave(lido, d));
    World w2(1);
    w2.setData(&d);
    applySave(w2, lido, nullptr);
    CHECK(ids(AbilitySystem::loadout(w2, *w2.player())) == escolha);

    Json sem = j;
    sem["progressao"].erase("habilidades");
    applySave(w2, saveFromJson(sem), nullptr);
    CHECK(ids(AbilitySystem::loadout(w2, *w2.player())) == ids(d.habilidades.defaultLoadout("robo", "artilheiro", true)));
    CHECK_FALSE(saveToJson(captureSave(w2, nullptr))["progressao"].contains("habilidades"));
}

TEST_CASE("Id que o personagem não pode usar cede a tecla a uma das padrão") {
    const AbilityDatabase& db = dados().habilidades;
    // Lista de um guerreiro num personagem que virou mago, com repetida e tecla vazia.
    const auto r = ids(db.loadout("elfo", "mago", true, {"golpe_decisivo", "rajada_runica", "", "rajada_runica"}));
    CHECK(r == Ids{"chama_runica", "rajada_runica", "", "passo_feerico"});
    CHECK(ids(db.loadout("elfo", "mago", true, {"nova_arcana"})) == Ids{"nova_arcana", "", "", ""});
}

TEST_CASE("Subir de nível avisa as habilidades da classe") {
    const AbilityDatabase& db = dados().habilidades;
    CHECK(ids(db.unlockedBetween("orc", 3, 8, "hacker")) == Ids{"furia_ferrugem", "sifao_dados", "travar_sistemas"});
    CHECK(ids(db.unlockedBetween("orc", 3, 8)) == Ids{"furia_ferrugem"});
}

TEST_CASE("Formato de classe no JSON: raça junto, passiva da árvore e erros") {
    AbilityDatabase db;
    std::string err;
    REQUIRE(db.loadFromJson(Json::parse(R"({"habilidades":[
        {"id":"so_elfo","raca":"elfo","classe":"mago"},
        {"id":"foco","classe":"mago","tipo":"passiva","efeito":{"mult_dano":2}}]})"), &err));
    CHECK(db.forClass("elfo", "mago").size() == 2);
    CHECK(ids(db.forClass("orc", "mago")) == Ids{"foco"});
    CHECK(db.forRace("elfo").empty());
    // Passiva de classe não liga sozinha pelo nível: é da árvore (#149).
    CHECK(db.passives("elfo", 30).multDano == doctest::Approx(1.0f));
    CHECK(db.unlockedBetween("orc", 0, 30, "mago").empty());

    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"habilidades":[{"id":"x"}]})"), &err));
    CHECK(err.find("sem raca nem classe") != std::string::npos);
    CHECK_FALSE(db.loadFromJson(Json::parse(R"({"habilidades":[{"id":"x","raca":"item","classe":"mago"}]})"), &err));
}

TEST_CASE("Texto da habilidade mostra dano no nível, efeitos e duração") {
    const GameData& d = dados();
    const auto tem = [&](const char* id, int nivel, const char* linha) {
        const auto l = abilityLines(*d.habilidades.find(id), d.habilidades.regras(), d.combate, nivel);
        return std::find(l.begin(), l.end(), linha) != l.end();
    };
    CHECK(tem("chama_runica", 1, "Dano arcano: 21"));
    CHECK(tem("chama_runica", 11, "Dano arcano: 32"));
    CHECK(tem("chama_runica", 1, "Efeito: Queimadura"));
    CHECK(tem("corte_giratorio", 1, "Atinge todos em 2,8 m"));
    CHECK(tem("estabilizadores", 1, "-25% de velocidade por 7 s"));
    CHECK(tem("olho_falcao", 1, "Alvos levam +25% de dano por 8 s"));
}
