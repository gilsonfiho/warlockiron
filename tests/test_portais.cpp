#include <doctest/doctest.h>

#include "arcano/ArcanoLayout.hpp"
#include "city/CityGenerator.hpp"
#include "portal/Portal.hpp"
#include "world/GameData.hpp"

using namespace warlock;

namespace {
const GameData& pdata() {
    static GameData d;
    static bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)ok;
    return d;
}

std::vector<Portal> fakePortals(int n) {
    std::vector<Portal> v;
    for (int i = 0; i < n; ++i) {
        Portal p;
        p.pos = {static_cast<float>(i) * 100.0f, 2.0f, 0.0f};
        v.push_back(p);
    }
    return v;
}

// Rede de teste: nexo com 5 portais (estados do portais.json) e eldoria com a âncora.
struct Rede {
    PortalNetwork net;
    RealmTravel viagem;
    Rede() {
        const PortalDefs& d = pdata().portais;
        net.setRealm("nexo", buildPortalInfos(d, "nexo", 1234, fakePortals(5), {}));
        net.setRealm("eldoria", buildPortalInfos(d, "eldoria", 3412, fakePortals(1), {}));
        viagem.reset("nexo");
    }
};
} // namespace

TEST_CASE("portais.json carrega e o sorteio de estados é determinístico") {
    const PortalDefs& d = pdata().portais;
    CHECK(d.rules().raioDescoberta > 0.0f);
    CHECK(d.state(PortalState::Instavel).pulso > 0.0f);
    CHECK(d.state(PortalState::Selado).atravessa == false);
    for (int i = 0; i < 7; ++i) CHECK(d.stateFor("nexo", i, 99) == d.stateFor("nexo", i, 99));
    // Os primeiros portais (estaveis_minimos) e a âncora de Eldoria são sempre estáveis.
    for (uint64_t seed = 0; seed < 50; ++seed) {
        for (int i = 0; i < d.worldRule("nexo").estaveisMinimos; ++i) CHECK(d.stateFor("nexo", i, seed) == PortalState::Estavel);
        CHECK(d.stateFor("eldoria", 0, seed) == PortalState::Estavel);
    }
    // Com muitos seeds aparecem os três estados no Nexo (as chances não são zero).
    bool inst = false, sel = false;
    for (uint64_t seed = 0; seed < 200; ++seed) {
        for (int i = 3; i < 7; ++i) {
            const PortalState s = d.stateFor("nexo", i, seed);
            inst = inst || s == PortalState::Instavel;
            sel = sel || s == PortalState::Selado;
        }
    }
    CHECK(inst);
    CHECK(sel);
}

TEST_CASE("portais.json inválido é recusado") {
    PortalDefs d;
    std::string err;
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"regras":{"raio_descoberta":0}})"), &err));
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"mundos":{"nexo":{"fixos":{"1":"roxo"}}}})"), &err));
    CHECK_FALSE(d.loadFromJson(Json::parse(R"({"estados":{"selado":{"cor":"vermelho"}}})"), &err));
    CHECK(d.loadFromJson(Json::parse("{}"), &err));
}

TEST_CASE("portais do Nexo gerados do arcano têm estado e nome") {
    const GameData& g = pdata();
    const CityLayout city = generateCity(g.cidade.mundo.seed, g.cidade);
    ArcanoDefs ad;
    REQUIRE(ad.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/arcano.json"));
    const ArcanoLayout lay = generateArcano(city, ad, city.seed);
    std::vector<std::string> nomes;
    for (const District& dist : city.distritos) nomes.push_back(dist.nome);
    const auto infos = buildPortalInfos(g.portais, "nexo", city.seed, lay.portais, nomes);
    REQUIRE(infos.size() == lay.portais.size());
    REQUIRE(infos.size() >= 3);
    for (size_t i = 0; i < infos.size(); ++i) {
        CHECK(infos[i].id == "nexo:" + std::to_string(i));
        CHECK_FALSE(infos[i].nome.empty());
        CHECK(infos[i].pos.x == lay.portais[i].pos.x);
    }
    CHECK(infos[0].estado == PortalState::Estavel);
}

TEST_CASE("aparência: instável treme e muda de cor, selado apaga") {
    const PortalDefs& d = pdata().portais;
    Portal v;
    v.corA = {1, 2, 3};
    PortalInfo info;
    info.estado = PortalState::Instavel;
    applyPortalLook(d, info, v);
    CHECK(v.instavel > 0.0f);
    CHECK(v.corA.r == 0xff);
    CHECK_FALSE(v.selado);
    info.estado = PortalState::Selado;
    applyPortalLook(d, info, v);
    CHECK(v.selado);
}

TEST_CASE("descoberta e custo da viagem rápida") {
    const PortalDefs& d = pdata().portais;
    Rede r;
    CHECK(r.net.find("nexo:2")->mundo == "nexo");
    CHECK(r.net.find("eldoria:0") != nullptr);
    CHECK(r.net.find("nexo:99") == nullptr);
    CHECK(r.net.find("lixo") == nullptr);
    // Nada descoberto: nenhum destino.
    CHECK(fastTravelOptions(d, r.net, r.viagem, "nexo:0", 100.0f).empty());
    CHECK(checkFastTravel(d, r.net, r.viagem, "nexo:0", "nexo:1", 100.0f) == TravelCheck::DestinoNaoDescoberto);

    REQUIRE(r.viagem.discover("nexo", 1));
    REQUIRE(r.viagem.discover("nexo", 2));
    REQUIRE(r.viagem.discover("eldoria", 0));
    const auto opts = fastTravelOptions(d, r.net, r.viagem, "nexo:0", 100.0f);
    REQUIRE(opts.size() == 3);
    // No mesmo mundo primeiro e do mais barato ao mais caro; outros mundos por último.
    CHECK(opts[0].destino->id == "nexo:1");
    CHECK(opts[1].destino->id == "nexo:2");
    CHECK(opts[2].destino->id == "eldoria:0");
    CHECK(opts[0].custo < opts[1].custo);
    CHECK(opts[2].custo == doctest::Approx(d.rules().custoBase + d.rules().custoEntreMundos));
    for (const TravelOption& o : opts) CHECK(o.estado == TravelCheck::Ok);
    CHECK(travelCost(d, *r.net.find("nexo:0"), *r.net.find("nexo:0")) == 0.0f);
}

TEST_CASE("viagem rápida: energia, mesmo portal e destino inválido") {
    const PortalDefs& d = pdata().portais;
    Rede r;
    r.viagem.discover("nexo", 1);
    CHECK(checkFastTravel(d, r.net, r.viagem, "nexo:0", "nexo:1", 100.0f) == TravelCheck::Ok);
    CHECK(checkFastTravel(d, r.net, r.viagem, "nexo:0", "nexo:1", 0.0f) == TravelCheck::SemEnergia);
    CHECK(checkFastTravel(d, r.net, r.viagem, "nexo:0", "nexo:0", 100.0f) == TravelCheck::MesmoPortal);
    CHECK(checkFastTravel(d, r.net, r.viagem, "nexo:0", "nexo:77", 100.0f) == TravelCheck::DestinoDesconhecido);
    CHECK(checkFastTravel(d, r.net, r.viagem, "xx:0", "nexo:1", 100.0f) == TravelCheck::SemOrigem);
    // A opção sem energia aparece, marcada.
    const auto opts = fastTravelOptions(d, r.net, r.viagem, "nexo:0", 0.0f);
    REQUIRE(opts.size() == 1);
    CHECK(opts[0].estado == TravelCheck::SemEnergia);
    // O custo nunca passa do teto.
    CHECK(travelCost(d, *r.net.find("nexo:0"), *r.net.find("eldoria:0")) <= d.rules().custoMaximo);
}

TEST_CASE("estados: instável e selado não fazem viagem rápida; selado não atravessa") {
    PortalDefs d;
    REQUIRE(d.loadFromJson(Json::parse(R"({"mundos":{"nexo":{"estaveis_minimos":1,
        "fixos":{"1":"instavel","2":"selado"}}}})")));
    PortalNetwork net;
    net.setRealm("nexo", buildPortalInfos(d, "nexo", 1, fakePortals(4), {}));
    RealmTravel v;
    v.reset("nexo");
    for (int i = 0; i < 4; ++i) v.discover("nexo", i);
    CHECK(checkFastTravel(d, net, v, "nexo:0", "nexo:1", 100.0f) == TravelCheck::DestinoInstavel);
    // Destinos: só os estáveis (0 é a origem, 3 estável).
    const auto opts = fastTravelOptions(d, net, v, "nexo:0", 100.0f);
    REQUIRE(opts.size() == 1);
    CHECK(opts[0].destino->id == "nexo:3");
    CHECK(checkFastTravel(d, net, v, "nexo:1", "nexo:3", 100.0f) == TravelCheck::OrigemInstavel);
    CHECK(checkFastTravel(d, net, v, "nexo:2", "nexo:3", 100.0f) == TravelCheck::OrigemSelado);
    CHECK(checkFastTravel(d, net, v, "nexo:0", "nexo:2", 100.0f) == TravelCheck::DestinoSelado);
    CHECK(canCross(d, *net.find("nexo:1")));
    CHECK_FALSE(canCross(d, *net.find("nexo:2")));
    CHECK(crossCost(d, *net.find("nexo:1")) == doctest::Approx(d.rules().custoInstavel));
    CHECK(crossCost(d, *net.find("nexo:0")) == 0.0f);
}

TEST_CASE("RealmTravel: Trocar distingue travessia entre mundos de viagem rápida no mesmo mundo") {
    // Regressão: ao devolver Trocar o mundo atual já é o destino, então comparar
    // destination() com current() tratava toda travessia como teleporte e o
    // jogador chegava a Eldoria sem o mundo carregado.
    const RealmRules regras;
    RealmTravel v;
    v.reset("nexo");
    REQUIRE(v.begin("eldoria", regras));
    CHECK_FALSE(v.sameWorldTravel());
    TravelStep passo = TravelStep::Nada;
    for (int i = 0; i < 1000 && passo != TravelStep::Trocar; ++i) passo = v.update(0.05f);
    REQUIRE(passo == TravelStep::Trocar);
    CHECK(v.current() == "eldoria");
    CHECK_FALSE(v.sameWorldTravel());
    for (int i = 0; i < 1000 && v.traveling(); ++i) v.update(0.05f);

    REQUIRE(v.begin("eldoria", regras, true));
    CHECK(v.sameWorldTravel());
    passo = TravelStep::Nada;
    for (int i = 0; i < 1000 && passo != TravelStep::Trocar; ++i) passo = v.update(0.05f);
    CHECK(passo == TravelStep::Trocar);
    CHECK(v.sameWorldTravel());
}

TEST_CASE("RealmTravel: viagem no mesmo mundo e descobertas no save") {
    const RealmRules regras;
    RealmTravel v;
    v.reset("nexo");
    CHECK_FALSE(v.begin("nexo", regras));
    CHECK(v.begin("nexo", regras, true));
    CHECK(v.traveling());
    // Descobertas sobrevivem ao save/load.
    v.discover("nexo", 3);
    v.discover("eldoria", 0);
    RealmTravel w;
    w.fromJson(v.toJson(), pdata().mundos);
    CHECK(w.discovered("nexo", 3));
    CHECK(w.discovered("eldoria", 0));
    CHECK_FALSE(w.discovered("nexo", 4));
}
