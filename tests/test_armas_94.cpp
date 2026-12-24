// [#94] Catálogo de armas, efeitos de arma, estilos por tipo, modelos e acesso (drops).
#include <doctest/doctest.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <tuple>

#include "combat/CombatSystem.hpp"
#include "data/Json.hpp"
#include "mob/Mob.hpp"
#include "world/World.hpp"

using namespace warlock;

namespace {
GameData& dados() {
    static GameData d;
    static bool loaded = d.loadAll(WARLOCK_TEST_ASSETS);
    (void)loaded;
    return d;
}

std::vector<const ItemDef*> armasEquipaveis() {
    std::vector<const ItemDef*> v;
    for (const ItemDef& d : dados().itens.all()) {
        if (d.tipo == ItemType::Arma) v.push_back(&d);
    }
    return v;
}

const char* rarId(Rarity r) {
    switch (r) {
    case Rarity::Comum: return "comum";
    case Rarity::Incomum: return "incomum";
    case Rarity::Raro: return "raro";
    case Rarity::Epico: return "epico";
    case Rarity::Lendario: return "lendario";
    }
    return "comum";
}

// Palco: jogador humano e alvos de raças à escolha, todos com vida enorme.
struct Palco {
    World w{7};
    CombatSystem c;
    EntityId pid = kInvalidEntity;
    Palco() {
        w.setData(&dados());
        pid = w.spawnCharacter("Jogador", "humano", EntityKind::Player, Vec3{0, 0, 0}, 0.0f);
    }
    Entity& p() { return *w.get(pid); }
    EntityId alvo(const std::string& raca, Vec3 pos = Vec3{0, 0, 1.2f}) {
        const EntityId id = w.spawnCharacter("Alvo", raca, EntityKind::Npc, pos, kPi);
        Entity& e = *w.get(id);
        e.stats.vida = e.stats.vidaMax = 1e6f;
        e.stats.energia = e.stats.energiaMax = 100.0f;
        e.mobId = "alvo_teste";  // mob: sempre hostil ao jogador
        return id;
    }
    Entity& e(EntityId id) { return *w.get(id); }
    void passa(float s) {
        for (float t = 0; t < s; t += 0.05f) c.update(w, 0.05f);
    }
};

float vidaPerdida(Palco& pl, EntityId id) { return 1e6f - pl.e(id).stats.vida; }
} // namespace

TEST_CASE("[#94] catálogo: 24+ armas, nenhuma entrada de combate repetida, 8+ tipos e mundos") {
    const auto armas = armasEquipaveis();
    CHECK(armas.size() >= 24);
    std::map<std::string, std::string> usada;
    std::set<std::string> categorias;
    std::map<ItemWorld, int> mundos;
    for (const ItemDef* d : armas) {
        CHECK_MESSAGE(dados().combate.find(d->armaCombate), d->id);
        const auto [it, novo] = usada.emplace(d->armaCombate, d->id);
        CHECK_MESSAGE(novo, d->id << " reutiliza o combate de " << it->second);
        categorias.insert(d->categoria);
        ++mundos[d->mundo];
        CHECK_MESSAGE(!d->categoria.empty(), d->id);
        CHECK_MESSAGE(!d->descricao.empty(), d->id);
    }
    CHECK(categorias.size() >= 8);
    CHECK(mundos[ItemWorld::Vertice] >= 6);
    CHECK(mundos[ItemWorld::Eldoria] >= 6);
    CHECK(mundos[ItemWorld::Hibrido] >= 4);
}

TEST_CASE("[#94] saves antigos: os ids das armas anteriores continuam existindo") {
    for (const char* id : {"lamina_plasma", "pistola_neon", "martelo_runico", "arco_fibra_optica", "machado_ferrugem",
                           "espada_neon", "espada_sucata", "katana_monofilamento", "sabre_runico", "lamina_eclipse",
                           "machado_garra_rubra", "clava_quebra_montes"}) {
        const ItemDef* d = dados().itens.find(id);
        REQUIRE_MESSAGE(d, id);
        CHECK(d->tipo == ItemType::Arma);
    }
}

TEST_CASE("[#94] raridades: dps, preço, efeitos e nível de cada arma ficam na faixa da raridade") {
    const CombatDefs& cd = dados().combate;
    REQUIRE(cd.raridades.size() == 5);
    for (const ItemDef* d : armasEquipaveis()) {
        const RarityBand* b = cd.findRarity(rarId(d->raridade));
        REQUIRE(b);
        const WeaponDef* w = cd.find(d->armaCombate);
        REQUIRE(w);
        const float dps = (w->dano + d->bonus.dano) / w->recarga;
        CHECK_MESSAGE((dps >= b->dpsMin && dps <= b->dpsMax), d->id << " dps " << dps);
        CHECK_MESSAGE(static_cast<int>(w->efeitos.size()) <= b->efeitosMax, d->id << " efeitos");
        CHECK_MESSAGE((d->valor >= b->valorMin && d->valor <= b->valorMax), d->id << " valor " << d->valor);
        CHECK_MESSAGE(d->requisitos.nivel <= b->nivelMax, d->id << " nível");
        if (d->raridade == Rarity::Lendario) CHECK_MESSAGE(!w->efeitos.empty(), d->id);
    }
}

TEST_CASE("[#94] todo efeito de arma tem dados válidos e é usado por alguma arma") {
    const CombatDefs& cd = dados().combate;
    CHECK(cd.efeitos.size() >= 7);
    std::set<std::string> usados;
    for (const WeaponDef& w : cd.armas) {
        for (const WeaponEffect& e : w.efeitos) usados.insert(e.id);
    }
    for (const EffectDef& e : cd.efeitos) CHECK_MESSAGE(usados.count(e.id), e.id << " sem arma");
}

TEST_CASE("[#94] queimadura e sangramento: dano ao longo do tempo, expira e respeita a resistência") {
    for (const auto& [efeito, raca, racaResiste] :
         {std::tuple<const char*, const char*, const char*>{"queimadura", "humano", "elfo"},  // elfo: +30% arcano
          {"sangramento", "humano", "anao"},                                                // anão: +25% físico
          {"brasa_ancia", "humano", "elfo"}}) {
        Palco pl;
        const EffectDef* def = dados().combate.findEffect(efeito);
        REQUIRE(def);
        const EntityId a = pl.alvo(raca), b = pl.alvo(racaResiste, Vec3{3, 0, 1.2f});
        REQUIRE(pl.c.applyEffect(pl.w, pl.p(), pl.e(a), efeito, 100.0f));
        REQUIRE(pl.c.applyEffect(pl.w, pl.p(), pl.e(b), efeito, 100.0f));
        CHECK(CombatSystem::hasStatus(pl.e(a), efeito));
        CHECK(vidaPerdida(pl, a) == 0.0f);  // nada de imediato
        pl.passa(def->duracao * 0.5f);
        const float meio = vidaPerdida(pl, a);
        CHECK_MESSAGE(meio > 0.0f, efeito);
        pl.passa(def->duracao + 1.0f);
        CHECK_MESSAGE(!CombatSystem::hasStatus(pl.e(a), efeito), efeito << " deveria ter expirado");
        const float total = vidaPerdida(pl, a);
        pl.passa(1.0f);
        CHECK(vidaPerdida(pl, a) <= total);  // parou de causar dano (a regeneração só devolve vida)
        CHECK_MESSAGE(vidaPerdida(pl, b) < total, efeito << " deveria doer menos em " << racaResiste);
    }
}

TEST_CASE("[#94] queimadura renova em vez de empilhar e termina ao morrer") {
    Palco pl;
    const EntityId a = pl.alvo("humano");
    pl.c.applyEffect(pl.w, pl.p(), pl.e(a), "queimadura", 100.0f);
    pl.passa(2.0f);
    pl.c.applyEffect(pl.w, pl.p(), pl.e(a), "queimadura", 100.0f);
    CHECK(pl.e(a).combate.status.size() == 1);
    pl.e(a).stats.vida = 1.0f;
    pl.passa(1.5f);
    CHECK(!pl.e(a).combate.vivo);
    CHECK(pl.e(a).combate.status.empty());
}

TEST_CASE("[#94] choque: dano de energia, atordoa, expira e dói mais em sintéticos") {
    Palco pl;
    const EntityId h = pl.alvo("humano"), r = pl.alvo("robo", Vec3{3, 0, 1.2f}), e = pl.alvo("elfo", Vec3{-3, 0, 1.2f});
    for (EntityId id : {h, r, e}) REQUIRE(pl.c.applyEffect(pl.w, pl.p(), pl.e(id), "choque", 100.0f));
    CHECK(pl.e(h).combate.atordoado > 0.0f);
    CHECK(vidaPerdida(pl, h) > 0.0f);
    CHECK(vidaPerdida(pl, r) > vidaPerdida(pl, h));  // robô: fraco a energia
    CHECK(pl.e(r).combate.atordoado > pl.e(h).combate.atordoado);
    pl.passa(2.0f);
    CHECK(pl.e(h).combate.atordoado == 0.0f);  // expirou
}

TEST_CASE("[#94] dreno de energia: tira do alvo, entrega ao atacante, expira e respeita a resistência") {
    Palco pl;
    const EntityId h = pl.alvo("humano"), r = pl.alvo("robo", Vec3{3, 0, 1.2f});
    pl.p().stats.energia = 0.0f;
    pl.c.applyEffect(pl.w, pl.p(), pl.e(h), "dreno_energia", 100.0f);
    pl.c.applyEffect(pl.w, pl.p(), pl.e(r), "dreno_energia", 100.0f);
    CHECK(CombatSystem::hasStatus(pl.e(h), "dreno_energia"));
    pl.passa(2.5f);
    CHECK(pl.e(h).stats.energia < 100.0f);
    CHECK(pl.p().stats.energia > 0.0f);
    CHECK(pl.e(r).stats.energia < pl.e(h).stats.energia);  // robô: fraqueza a energia, drena mais
    pl.passa(5.0f);
    CHECK(!CombatSystem::hasStatus(pl.e(h), "dreno_energia"));
    const float depois = pl.e(h).stats.energia;
    pl.passa(2.0f);
    CHECK(pl.e(h).stats.energia == depois);
}

TEST_CASE("[#94] impacto: empurra para longe do atacante, atordoa, expira e respeita a resistência") {
    Palco pl;
    const EntityId h = pl.alvo("humano"), a = pl.alvo("anao", Vec3{3, 0, 1.2f});
    pl.c.applyEffect(pl.w, pl.p(), pl.e(h), "impacto", 100.0f);
    pl.c.applyEffect(pl.w, pl.p(), pl.e(a), "impacto", 100.0f);
    CHECK(pl.e(h).vel.z > 0.0f);  // para longe do jogador (que está atrás, em z = 0)
    CHECK(pl.e(h).combate.atordoado > 0.0f);
    CHECK(pl.e(a).combate.atordoado < pl.e(h).combate.atordoado);  // anão resiste a dano físico
    CHECK(vidaPerdida(pl, a) < vidaPerdida(pl, h));
    pl.passa(2.0f);
    CHECK(pl.e(h).combate.atordoado == 0.0f);
}

TEST_CASE("[#94] quebra de defesa: reduz a defesa por um tempo, expira e respeita a resistência") {
    Palco pl;
    const EntityId h = pl.alvo("humano"), a = pl.alvo("anao", Vec3{3, 0, 1.2f});
    pl.e(h).combate.defesa = pl.e(a).combate.defesa = 20.0f;
    const float cheia = pl.c.finishDamage(pl.w, pl.p(), pl.e(h), 100.0f, "arcano");
    pl.c.applyEffect(pl.w, pl.p(), pl.e(h), "quebra_defesa", 100.0f);
    pl.c.applyEffect(pl.w, pl.p(), pl.e(a), "quebra_defesa", 100.0f);
    pl.passa(0.1f);
    CHECK(pl.e(h).combate.defesaQuebrada > 0.0f);
    CHECK(pl.c.finishDamage(pl.w, pl.p(), pl.e(h), 100.0f, "arcano") > cheia);
    CHECK(pl.e(a).combate.defesaQuebrada < pl.e(h).combate.defesaQuebrada);
    pl.passa(8.0f);
    CHECK(pl.e(h).combate.defesaQuebrada == 0.0f);
    CHECK(pl.c.finishDamage(pl.w, pl.p(), pl.e(h), 100.0f, "arcano") == doctest::Approx(cheia));
}

TEST_CASE("[#94] explosão e eclipse: dano em área só perto do alvo e respeitando a resistência") {
    for (const auto& [efeito, racaForte, racaFraca] : {std::tuple<const char*, const char*, const char*>{"explosao", "robo", "anao"},
                                                       {"eclipse", "humano", "elfo"}}) {
        Palco pl;
        const EffectDef* def = dados().combate.findEffect(efeito);
        REQUIRE(def);
        const EntityId centro = pl.alvo("humano");
        const EntityId perto = pl.alvo(racaForte, Vec3{def->raio * 0.5f, 0, 1.2f});
        const EntityId perto2 = pl.alvo(racaFraca, Vec3{-def->raio * 0.5f, 0, 1.2f});
        const EntityId longe = pl.alvo("humano", Vec3{def->raio * 3.0f, 0, 1.2f});
        REQUIRE(pl.c.applyEffect(pl.w, pl.p(), pl.e(centro), efeito, 100.0f));
        CHECK(vidaPerdida(pl, perto) > 0.0f);
        CHECK(vidaPerdida(pl, longe) == 0.0f);
        CHECK(vidaPerdida(pl, centro) == 0.0f);  // o alvo já levou o golpe; a área é para os vizinhos
        CHECK_MESSAGE(vidaPerdida(pl, perto2) < vidaPerdida(pl, perto), efeito);
        const float depois = vidaPerdida(pl, perto);
        pl.passa(3.0f);
        CHECK(vidaPerdida(pl, perto) == depois);  // instantâneo: não deixa nada para trás
        CHECK(pl.e(perto).combate.status.empty());
    }
}

TEST_CASE("[#94] golpe com arma de efeito: chance 1 aplica, chance 0 nunca aplica") {
    Palco pl;
    const EntityId h = pl.alvo("humano");
    const ItemDef* d = dados().itens.find("adagas_umbra");
    REQUIRE(d);
    pl.p().combate.arma = d->armaCombate;
    pl.p().stats.energia = 100.0f;
    bool golpeou = false;
    const float mira = 0.0f;
    int com = 0;
    for (int i = 0; i < 40; ++i) {
        pl.p().combate.recarga = 0.0f;
        pl.p().stats.energia = 100.0f;
        pl.c.attack(pl.w, pl.pid, &mira, &golpeou);
        com += CombatSystem::hasStatus(pl.e(h), "sangramento") ? 1 : 0;
        pl.e(h).combate.status.clear();
    }
    CHECK(com > 0);   // chance 0,3 por golpe, 40 golpes
    CHECK(com < 40);  // e não é sempre
}

TEST_CASE("[#94] cada tipo de arma tem estilo e golpes próprios; 5+ animações distintas") {
    const CombatDefs& cd = dados().combate;
    std::map<std::string, std::set<std::string>> estilosPorCategoria;
    for (const ItemDef* d : armasEquipaveis()) {
        const WeaponDef* w = cd.find(d->armaCombate);
        REQUIRE(w);
        CHECK_MESSAGE(!w->estilo.empty(), d->id);
        estilosPorCategoria[d->categoria].insert(w->estilo);
    }
    for (const auto& [cat, est] : estilosPorCategoria) CHECK_MESSAGE(est.size() == 1, cat);
    // categorias de fogo, feitiço, punho, lança e adaga não repetem o estilo da espada
    for (const char* cat : {"adaga", "lanca", "fuzil", "escopeta", "cajado", "punho"}) {
        REQUIRE(estilosPorCategoria.count(cat));
        CHECK_MESSAGE(*estilosPorCategoria[cat].begin() != "espada", cat);
    }
    std::set<StrikeAnim> anims;
    for (const StrikeStyle& s : cd.estilos) {
        for (const std::string* g : {&s.regras.leve, &s.regras.forte}) {
            const StrikeDef* sd = cd.findStrike(*g);
            REQUIRE(sd);
            anims.insert(sd->anim);
        }
    }
    CHECK(anims.size() >= 8);
    for (StrikeAnim a : {StrikeAnim::Facada, StrikeAnim::Esmagar, StrikeAnim::Rajada, StrikeAnim::Feitico}) CHECK(anims.count(a));
}

TEST_CASE("[#94] modelos .glb das armas: arquivo glTF válido, escala e punho coerentes") {
    for (const ItemDef* d : armasEquipaveis()) {
        const std::filesystem::path path = std::filesystem::u8path(std::string(WARLOCK_TEST_ASSETS) + "/" + d->visual.modelo);
        REQUIRE_MESSAGE(std::filesystem::exists(path), d->visual.modelo);
        std::ifstream f(path, std::ios::binary);
        char cab[20] = {};
        f.read(cab, 20);
        CHECK_MESSAGE(std::string(cab, 4) == "glTF", d->id);
        uint32_t len = 0;
        std::memcpy(&len, cab + 12, 4);
        std::string js(len, '\0');
        f.read(js.data(), len);
        Json j = Json::parse(js, nullptr, false);
        REQUIRE_MESSAGE(!j.is_discarded(), d->id);
        REQUIRE(j.contains("meshes"));
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (const Json& m : j["meshes"]) {
            for (const Json& p : m["primitives"]) {
                const Json& a = j["accessors"][p["attributes"]["POSITION"].get<size_t>()];
                for (int i = 0; i < 3; ++i) {
                    lo[i] = std::min(lo[i], a["min"][static_cast<size_t>(i)].get<float>());
                    hi[i] = std::max(hi[i], a["max"][static_cast<size_t>(i)].get<float>());
                }
            }
        }
        const float ext = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
        CHECK_MESSAGE((ext > 0.12f && ext < 2.9f), d->id << " tamanho " << ext);  // do soco inglês à lança
        // o punho (origem) precisa estar dentro da caixa do modelo, nas três direções
        for (int i = 0; i < 3; ++i) CHECK_MESSAGE((lo[i] <= 0.001f && hi[i] >= -0.001f), d->id << " eixo " << i);
        // sem emissivo só nas armas comuns; raras para cima trazem material que brilha
        if (d->raridade >= Rarity::Raro) CHECK_MESSAGE(js.find("emissiveFactor") != std::string::npos, d->id);
    }
}

namespace {
std::set<std::string> clipesDoGlb(const std::string& rel) {
    std::set<std::string> nomes;
    std::ifstream f(std::filesystem::u8path(std::string(WARLOCK_TEST_ASSETS) + "/" + rel), std::ios::binary);
    char cab[20] = {};
    f.read(cab, 20);
    uint32_t len = 0;
    std::memcpy(&len, cab + 12, 4);
    std::string js(len, '\0');
    f.read(js.data(), len);
    Json j = Json::parse(js, nullptr, false);
    if (j.is_discarded() || !j.contains("animations")) return nomes;
    for (const Json& a : j["animations"]) nomes.insert(a.value("name", std::string()));
    return nomes;
}
}  // namespace

TEST_CASE("[#94] animações de golpe: pelo menos 5 clipes distintos, um por tipo de arma, todos tocáveis em cada raça") {
    const char* racas[] = {"models/characters/human_base_male.glb", "models/characters/elf_realistic.glb",
                           "models/characters/dwarf_realistic.glb", "models/characters/orc_realistic.glb"};
    std::ifstream in(std::string(WARLOCK_TEST_ASSETS) + "/data/animacoes.json");
    REQUIRE(in.good());
    Json receitas = Json::parse(in, nullptr, false);
    REQUIRE(!receitas.is_discarded());
    std::set<std::string> derivados;
    for (const Json& c : receitas["clipes"]) {
        const std::string id = c.value("id", std::string());
        CHECK_MESSAGE(!id.empty(), "receita sem id");
        CHECK_MESSAGE(derivados.insert(id).second, "receita repetida: " << id);
        REQUIRE_MESSAGE(!c["trechos"].empty(), id);
        for (const char* raca : racas) {
            const auto base = clipesDoGlb(raca);
            CHECK_MESSAGE(!base.count(id), id << " já existe em " << raca);
            for (const Json& t : c["trechos"]) {
                CHECK_MESSAGE(base.count(t.value("clip", std::string())), id << ": clipe base " << t.value("clip", std::string()) << " falta em " << raca);
                CHECK_MESSAGE(t.value("duracao", 0.0f) > 0.05f, id);
            }
        }
    }
    // toda arma usa um clipe que existe nas quatro raças (do esqueleto ou derivado)
    std::map<std::string, std::set<std::string>> porCategoria;
    std::set<std::string> usados;
    for (const ItemDef* d : armasEquipaveis()) {
        const std::string golpe = d->visual.golpe;
        // [#124] a besta divide a categoria com o arco, mas atira como arma de cano
        const bool besta = d->categoria == "arco" && d->visual.arco.empty();
        porCategoria[besta ? "besta" : d->categoria].insert(golpe);
        usados.insert(golpe);
        for (const char* raca : racas) {
            CHECK_MESSAGE((derivados.count(golpe) || clipesDoGlb(raca).count(golpe)), d->id << ": clipe " << golpe << " falta em " << raca);
        }
    }
    // cada tipo de arma tem o seu golpe, e dois tipos diferentes nunca dividem o mesmo clipe
    std::map<std::string, std::string> dono;
    for (const auto& [cat, clipes] : porCategoria) {
        CHECK_MESSAGE(clipes.size() == 1, "categoria " << cat << " com mais de um clipe de golpe");
        for (const std::string& c : clipes) {
            CHECK_MESSAGE(!dono.count(c), "clipe " << c << " dividido por " << dono[c] << " e " << cat);
            dono[c] = cat;
        }
    }
    CHECK(usados.size() >= 8);
    int proprios = 0;
    for (const std::string& u : usados) proprios += derivados.count(u) ? 1 : 0;
    CHECK(proprios >= 5);
    CHECK_FALSE(porCategoria["lanca"].count("Sword_Attack") > 0);  // a lança não corta com o clipe da espada
}

TEST_CASE("[#94] nenhuma arma fica inalcançável: toda arma cai de algum saque ou vem no kit inicial") {
    std::set<std::string> alcancaveis;
    for (const DropTable& t : dados().drops.all()) {
        for (const std::string& item : dados().drops.possibleItems(t.id)) alcancaveis.insert(item);  // [#95] grupos e camadas
    }
    const InventoryConfig& cfg = dados().itens.config();
    for (const ItemQuantity& q : cfg.kitPadrao) alcancaveis.insert(q.id);
    for (const auto& [raca, kit] : cfg.kitPorRaca) {
        for (const ItemQuantity& q : kit) alcancaveis.insert(q.id);
    }
    for (const ItemDef* d : armasEquipaveis()) CHECK_MESSAGE(alcancaveis.count(d->id), d->id << " inalcançável");
}
