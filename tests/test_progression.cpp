#include <doctest/doctest.h>

#include <filesystem>

#include "progression/Progression.hpp"
#include "save/SaveGame.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {

const GameData& dados() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

} // namespace

TEST_CASE("Curva de XP carregada de progressao.json") {
    const ProgressionDef& def = dados().progressao;
    REQUIRE_FALSE(def.empty());
    CHECK(def.nivelMaximo() == 30);
    CHECK(def.xpParaProximo(1) == 150);
    CHECK(def.xpParaProximo(def.nivelMaximo()) == 0);
    // Cresce a cada nível e é sempre múltiplo de 10.
    for (int n = 1; n < def.nivelMaximo() - 1; ++n) {
        CHECK(def.xpParaProximo(n + 1) > def.xpParaProximo(n));
        CHECK(def.xpParaProximo(n) % 10 == 0);
    }
    CHECK(def.xpTotalAte(1) == 0);
    CHECK(def.xpTotalAte(3) == def.xpParaProximo(1) + def.xpParaProximo(2));
}

TEST_CASE("Ganho de XP sem subir de nível") {
    const ProgressionDef& def = dados().progressao;
    Progress p;
    const XpGain g = addXp(p, 100, def, "humano");
    CHECK(p.nivel == 1);
    CHECK(p.xp == 100);
    CHECK(g.niveisGanhos() == 0);
    CHECK(g.xpAplicado == 100);
    CHECK(addXp(p, 0, def, "humano").xpAplicado == 0);
    CHECK(addXp(p, -50, def, "humano").xpAplicado == 0);
    CHECK(p.xp == 100);
}

TEST_CASE("Subida exata e subida de vários níveis de uma vez") {
    const ProgressionDef& def = dados().progressao;
    Progress p;
    XpGain g = addXp(p, def.xpParaProximo(1), def, "elfo");
    CHECK(p.nivel == 2);
    CHECK(p.xp == 0);
    CHECK(g.niveisGanhos() == 1);
    CHECK(g.pontosGanhos == def.pontosPorNivel());
    // Nível 2 não libera título e dá o primeiro ganho racial do elfo (magia).
    CHECK(g.desbloqueios.empty());
    CHECK(p.racial.magia == 1);

    Progress q;
    const int64_t total = def.xpTotalAte(6) + 37;
    g = addXp(q, total, def, "anao");
    CHECK(q.nivel == 6);
    CHECK(q.xp == 37);
    CHECK(g.nivelAnterior == 1);
    CHECK(g.nivelNovo == 6);
    CHECK(g.niveisGanhos() == 5);
    CHECK(q.pontosLivres == 5 * def.pontosPorNivel());
    REQUIRE(g.desbloqueios.size() == 1);  // título do nível 5
    CHECK(g.desbloqueios[0].tipo == "titulo");
    // Anão: ciclo vigor, tecnologia, forca nos níveis 2, 4 e 6.
    CHECK(q.racial.vigor == 1);
    CHECK(q.racial.tecnologia == 1);
    CHECK(q.racial.forca == 1);
}

TEST_CASE("Nível máximo trava e descarta o excedente") {
    const ProgressionDef& def = dados().progressao;
    Progress p;
    const XpGain g = addXp(p, def.xpTotalAte(def.nivelMaximo()) + 99999, def, "orc");
    CHECK(p.nivel == def.nivelMaximo());
    CHECK(p.xp == 0);
    CHECK(g.xpAplicado == def.xpTotalAte(def.nivelMaximo()));
    CHECK(p.pontosLivres == (def.nivelMaximo() - 1) * def.pontosPorNivel());
    // Depois do máximo, XP não entra.
    const XpGain g2 = addXp(p, 500, def, "orc");
    CHECK(g2.xpAplicado == 0);
    CHECK(p.nivel == def.nivelMaximo());
    CHECK(p.xp == 0);
}

TEST_CASE("XP de abate escala pela diferença de nível") {
    const ProgressionDef& def = dados().progressao;
    const int64_t igual = def.xpAbate(5, 5);
    CHECK(igual == 20 + 8 * 5);
    CHECK(def.xpAbate(7, 5) > igual);
    CHECK(def.xpAbate(3, 5) < igual);
    CHECK(def.multiplicadorAbate(50, 1) == doctest::Approx(1.5f));  // teto
    CHECK(def.multiplicadorAbate(10, 17) == doctest::Approx(0.1f));  // piso
    CHECK(def.xpAbate(1, 9) == 0);                                   // 8 níveis abaixo: cinza
    CHECK(def.xpMissao(MissionKind::Principal, 3) > def.xpMissao(MissionKind::Secundaria, 3));
    CHECK(def.xpDescoberta(DiscoveryKind::Distrito, 1) == 160);
    CHECK(def.xpDescoberta(DiscoveryKind::Distrito, 1) > def.xpDescoberta(DiscoveryKind::Local, 1));
}

TEST_CASE("Pontos de atributo e ficha com o nível") {
    const GameData& d = dados();
    const RaceDef* humano = d.racas.find("humano");
    REQUIRE(humano);
    Progress p;
    CHECK_FALSE(spendAttributePoint(p, "forca"));  // sem pontos
    addXp(p, d.progressao.xpTotalAte(3), d.progressao, "humano");
    REQUIRE(p.pontosLivres == 2);
    CHECK_FALSE(spendAttributePoint(p, "carisma"));
    CHECK(spendAttributePoint(p, "vigor"));
    CHECK(spendAttributePoint(p, "vigor"));
    CHECK_FALSE(spendAttributePoint(p, "vigor"));
    CHECK(effectiveAttributes(*humano, {}, p).vigor == humano->atributos.vigor + 2);

    const DerivedStats base = computeStats(*humano);
    const DerivedStats nivel1 = computeStats(*humano, {}, Progress{}, d.progressao);
    CHECK(nivel1.vidaMax == doctest::Approx(base.vidaMax));  // nível 1 = ficha da raça
    const DerivedStats s = computeStats(*humano, {}, p, d.progressao);
    // +2 níveis de vida, +2 vigor (6 cada) e o ganho racial do nível 2 (tecnologia).
    CHECK(s.vidaMax == doctest::Approx(base.vidaMax + 2 * d.progressao.vidaPorNivel() + 12.0f));
    CHECK(s.energiaMax > base.energiaMax);
}

TEST_CASE("Levar do nível 1 ao máximo é viável (6 a 15 horas no ritmo médio)") {
    const ProgressionDef& def = dados().progressao;
    const double minutos = def.minutosAteMaximo();
    MESSAGE("nível 1 ao ", def.nivelMaximo(), ": ", minutos / 60.0, " horas");
    CHECK(minutos > 6 * 60);
    CHECK(minutos < 15 * 60);
    // Nenhum nível isolado passa de 40 minutos.
    for (int n = 1; n < def.nivelMaximo(); ++n) CHECK(def.minutosNoNivel(n) < 40.0);
}

TEST_CASE("Nível e XP persistem no save e saves antigos carregam no nível 1") {
    const GameData& d = dados();
    World w(4242);
    w.setData(&d);
    const EntityId id = w.spawnCharacter("Vex", "robo", EntityKind::Player, {0, 0, 0}, 0.0f);
    Entity* e = w.get(id);
    addXp(e->progresso, d.progressao.xpTotalAte(4) + 55, d.progressao, "robo");
    spendAttributePoint(e->progresso, "forca");
    applyProgressionStats(*e, *d.racas.find("robo"), classTraits(d.classes, *e), d.progressao, true);
    const float vidaMax = e->stats.vidaMax;

    SaveData s = captureSave(w, nullptr);
    s.descobertas = {"centro_neon", "zona_industrial"};
    const SaveData lido = saveFromJson(saveToJson(s));
    CHECK(lido.versao == kSaveVersao);
    CHECK(lido.progresso.nivel == 4);
    CHECK(lido.progresso.xp == 55);
    CHECK(lido.progresso.pontosLivres == 2);
    CHECK(lido.progresso.gastos.forca == 1);
    CHECK(lido.descobertas.size() == 2);

    World w2(4242);
    w2.setData(&d);
    applySave(w2, lido, nullptr);
    REQUIRE(w2.player());
    CHECK(w2.player()->progresso.nivel == 4);
    CHECK(w2.player()->stats.vidaMax == doctest::Approx(vidaMax));

    // Save da versão 1: sem "progressao" nem "descobertas".
    Json antigo = saveToJson(s);
    antigo["versao"] = 1;
    antigo.erase("progressao");
    antigo.erase("descobertas");
    const SaveData v1 = saveFromJson(antigo);
    CHECK(v1.progresso.nivel == 1);
    CHECK(v1.progresso.xp == 0);
    CHECK(v1.descobertas.empty());
    World w3(4242);
    w3.setData(&d);
    applySave(w3, v1, nullptr);
    REQUIRE(w3.player());
    CHECK(w3.player()->progresso.nivel == 1);
    CHECK(w3.player()->stats.vidaMax == doctest::Approx(
        computeStats(*d.racas.find("robo"), classTraits(d.classes, *w3.player()), Progress{}, d.progressao).vidaMax));
}
