#include <doctest/doctest.h>

#include <cmath>

#include "arcano/ArcanoLayout.hpp"
#include "arcano/Glyphs.hpp"
#include "city/CityGenerator.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const GameData& arcData() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

const ArcanoDefs& arcDefs() {
    static ArcanoDefs a;
    static bool ok = a.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/arcano.json");
    REQUIRE(ok);
    return a;
}

const CityLayout& arcCity() {
    static CityLayout c = generateCity(arcData().cidade.mundo.seed, arcData().cidade);
    return c;
}

size_t countIn(const std::vector<Crystal>& v, const CityLayout& city, const char* id) {
    size_t n = 0;
    for (const Crystal& k : v) {
        if (city.distritos[static_cast<size_t>(k.distrito)].id == id) ++n;
    }
    return n;
}
} // namespace

TEST_CASE("arcano.json carrega os três distritos com paleta") {
    const ArcanoDefs& a = arcDefs();
    for (const char* id : {"centro_neon", "zona_industrial", "bosque_sintetico"}) {
        const ArcanoDistrict* d = a.find(id);
        REQUIRE(d);
        CHECK_FALSE(d->paleta.empty());
    }
    CHECK(a.find("bosque_sintetico")->vagalumes > a.find("centro_neon")->vagalumes);
    CHECK(a.find("bosque_sintetico")->portais > a.find("centro_neon")->portais);
    CHECK_FALSE(a.aurora.cores.empty());
}

TEST_CASE("Glifos são determinísticos e ficam dentro de 0..1") {
    const auto a = generateGlyphs(32, 99);
    const auto b = generateGlyphs(32, 99);
    const auto c = generateGlyphs(32, 100);
    REQUIRE(a.size() == 32);
    bool igual = true;
    bool difere = false;
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK_FALSE(a[i].tracos.empty());
        if (a[i].tracos.size() != b[i].tracos.size()) igual = false;
        if (a[i].tracos.size() != c[i].tracos.size()) difere = true;
        for (const GlyphStroke& s : a[i].tracos) {
            for (float v : {s.x0, s.y0, s.x1, s.y1}) {
                CHECK(v >= 0.0f);
                CHECK(v <= 1.0f);
            }
        }
    }
    CHECK(igual);
    CHECK(difere);
}

TEST_CASE("A camada arcana é determinística pelo seed") {
    const ArcanoLayout a = generateArcano(arcCity(), arcDefs(), 7);
    const ArcanoLayout b = generateArcano(arcCity(), arcDefs(), 7);
    const ArcanoLayout c = generateArcano(arcCity(), arcDefs(), 8);
    REQUIRE(a.runas.size() == b.runas.size());
    REQUIRE(a.glifos.size() == b.glifos.size());
    REQUIRE(a.cristais.size() == b.cristais.size());
    REQUIRE(a.portais.size() == b.portais.size());
    for (size_t i = 0; i < a.cristais.size(); ++i) CHECK(a.cristais[i].pos == b.cristais[i].pos);
    for (size_t i = 0; i < a.portais.size(); ++i) CHECK(a.portais[i].pos == b.portais[i].pos);
    bool difere = a.cristais.size() != c.cristais.size();
    for (size_t i = 0; !difere && i < a.cristais.size(); ++i) difere = !(a.cristais[i].pos == c.cristais[i].pos);
    CHECK(difere);
}

TEST_CASE("A cidade tem runas, glifos, cristais e portais, mais densos no bosque") {
    const CityLayout& city = arcCity();
    const ArcanoLayout a = generateArcano(city, arcDefs(), city.seed);
    CHECK(a.runas.size() >= 6);
    CHECK(a.glifos.size() >= 10);
    CHECK(a.cristais.size() >= 10);
    CHECK(a.portais.size() >= 3);
    CHECK(countIn(a.cristais, city, "bosque_sintetico") > countIn(a.cristais, city, "zona_industrial"));
    // Soma de portais por distrito não passa do configurado.
    size_t portaisBosque = 0;
    for (const Portal& p : a.portais) {
        if (city.distritos[static_cast<size_t>(p.distrito)].id == "bosque_sintetico") ++portaisBosque;
    }
    CHECK(portaisBosque <= static_cast<size_t>(arcDefs().find("bosque_sintetico")->portais));
}

TEST_CASE("Posições arcanas respeitam os limites e as colisões") {
    const CityLayout& city = arcCity();
    const ArcanoLayout a = generateArcano(city, arcDefs(), city.seed);
    const AABB lim = city.bounds();
    for (const RuneCircle& r : a.runas) {
        CHECK(r.raio > 0.5f);
        CHECK(r.pos.x > lim.min.x);
        CHECK(r.pos.x < lim.max.x);
        CHECK(r.pos.z > lim.min.z);
        CHECK(r.pos.z < lim.max.z);
    }
    for (const Portal& p : a.portais) CHECK(city.isFree({p.pos.x, 0.0f, p.pos.z}, p.raio));
    for (const Crystal& k : a.cristais) {
        CHECK(k.pos.y > 1.0f);
        CHECK(city.isFree({k.pos.x, 0.0f, k.pos.z}, 0.2f));
    }
    for (const FloatingGlyph& g : a.glifos) {
        CHECK(std::abs(length(g.normal) - 1.0f) < 1e-3f);
        CHECK(g.glifo >= 0);
        CHECK(g.glifo < arcDefs().glifosNoAtlas);
    }
}

TEST_CASE("arcano desligado não gera nada") {
    ArcanoDefs d = arcDefs();
    d.ativo = false;
    const ArcanoLayout a = generateArcano(arcCity(), d, 1);
    CHECK(a.runas.empty());
    CHECK(a.cristais.empty());
    CHECK(a.portais.empty());
}

TEST_CASE("Aura de NPC: campo do npcs.json e raça") {
    const ArcanoDefs& a = arcDefs();
    Rgb cor;
    CHECK(a.auraFor("elfo", "", cor));
    CHECK(a.auraFor("ia_holografica", "", cor));
    CHECK_FALSE(a.auraFor("orc", "", cor));
    CHECK(a.auraFor("humano", "arcana", cor));
    CHECK_FALSE(a.auraFor("elfo", "nenhuma", cor));
}
