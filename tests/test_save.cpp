#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <fstream>

#include "item/Inventory.hpp"
#include "save/SaveGame.hpp"
#include "save/SavePaths.hpp"
#include "world/GameData.hpp"
#include "world/World.hpp"

using namespace warlock;

TEST_CASE("Cada personagem novo ganha um save próprio") {
    namespace fs = std::filesystem;
    const fs::path pasta = fs::temp_directory_path() / "warlock_test_saves";
    fs::remove_all(pasta);
    fs::create_directories(pasta);
    const std::string dir = pasta.string();

    CHECK(listarSaves(dir).empty());
    CHECK(novoSavePath(dir) == savePathIn(dir));

    std::ofstream(savePathIn(dir)) << "{}";
    CHECK(novoSavePath(dir) == dir + "/save-2.json");

    std::ofstream(dir + "/save-2.json") << "{}";
    std::ofstream(dir + "/config.json") << "{}";
    std::ofstream(dir + "/save-2.json.tmp") << "{}";
    std::ofstream(dir + "/save-copia.json") << "{}";
    fs::last_write_time(savePathIn(dir), fs::file_time_type::clock::now() - std::chrono::hours(1));
    CHECK(listarSaves(dir) == std::vector<std::string>{dir + "/save-2.json", savePathIn(dir)});
    CHECK(novoSavePath(dir) == dir + "/save-3.json");
    fs::remove_all(pasta);
}

TEST_CASE("Save ida e volta preserva o jogador e as facções") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    World w(98765);
    w.setData(&data);
    const EntityId id = w.spawnCharacter("Zé Ação", "androide", EntityKind::Player, {12, 0, -7}, 1.5f);
    w.get(id)->stats.vida = 42.0f;
    data.faccoes.setRelation("conselho_neon", "rede_ia", -77);

    SaveData s = captureSave(w, &data.faccoes);
    s.distritoAtual = "centro_neon";
    const std::string path =
        (std::filesystem::temp_directory_path() / "warlock_test_save.json").string();
    std::string err;
    REQUIRE_MESSAGE(writeSave(path, s, &err), err);
    CHECK(saveExists(path));

    GameData data2;
    REQUIRE(data2.loadAll(WARLOCK_TEST_ASSETS));
    auto loaded = readSave(path, &err);
    REQUIRE_MESSAGE(loaded.has_value(), err);
    CHECK(loaded->nomeJogador == "Zé Ação");
    CHECK(loaded->seedMundo == 98765u);
    CHECK(loaded->distritoAtual == "centro_neon");

    World w2(loaded->seedMundo);
    w2.setData(&data2);
    applySave(w2, *loaded, &data2.faccoes);
    const Entity* p = w2.player();
    REQUIRE(p);
    CHECK(p->racaId == "androide");
    CHECK(p->pos.x == doctest::Approx(12.0f));
    CHECK(p->yaw == doctest::Approx(1.5f));
    CHECK(p->stats.vida == doctest::Approx(42.0f));
    CHECK(data2.faccoes.relation("rede_ia", "conselho_neon") == -77);
    std::filesystem::remove(path);
}

TEST_CASE("Save inexistente ou corrompido não derruba o jogo") {
    std::string err;
    CHECK_FALSE(readSave("nao_existe_123.json", &err).has_value());
    CHECK_FALSE(err.empty());
}

TEST_CASE("Caminho fora de UTF-8 (página de código do Windows) não lança exceção") {
    Json j;
    std::string err;
    // "Área" em Windows-1252: 0xC1 sozinho não é UTF-8 válido.
    CHECK_FALSE(loadJsonFile(std::string("\xC1rea_que_nao_existe/x.json"), j, &err));
    CHECK_FALSE(err.empty());
}

// Bug do Continuar: o personagem voltava como humano sem roupa. Ida e volta completa
// para as raças com roupa e arma do kit inicial equipadas.
TEST_CASE("Save ida e volta preserva raça, nível, roupa e arma equipadas") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    for (const char* raca : {"elfo", "anao", "orc"}) {
        CAPTURE(raca);
        World w(4242);
        w.setData(&data);
        const EntityId id = w.spawnCharacter("Teste", raca, EntityKind::Player, {30, 0, -18}, 0.7f);
        Entity* p = w.get(id);
        REQUIRE(p);
        Progress prog;
        prog.nivel = 3;
        prog.xp = 55;
        restoreProgress(*p, prog, &data);

        Inventory inv(&data.itens);
        inv.giveStarterKit(raca);
        const EquipContext ctx{raca, {}, 3};
        for (int i = 0; i < inv.capacidade(); ++i) {
            const ItemDef* d = inv.slot(i).empty() ? nullptr : data.itens.find(inv.slot(i).id);
            if (d && d->equipavel() && inv.equipped(d->slot).empty()) inv.equip(i, ctx);
        }

        SaveData s = captureSave(w, &data.faccoes);
        s.inventario = inv.toJson();
        s.extra["glossario"] = Json{{"x", 1}};
        const std::string path =
            (std::filesystem::temp_directory_path() / "warlock_test_save_raca.json").string();
        std::string err;
        REQUIRE_MESSAGE(writeSave(path, s, &err), err);
        auto loaded = readSave(path, &err);
        REQUIRE_MESSAGE(loaded.has_value(), err);
        CHECK(loaded->racaId == raca);
        CHECK(loaded->faccaoId == p->faccaoId);
        CHECK(loaded->extra.contains("glossario"));

        World w2(loaded->seedMundo);
        w2.setData(&data);
        applySave(w2, *loaded, nullptr);
        const Entity* q = w2.player();
        REQUIRE(q);
        CHECK(q->racaId == raca);
        CHECK(q->faccaoId == p->faccaoId);
        CHECK(q->progresso.nivel == 3);
        CHECK(q->progresso.xp == 55);
        CHECK(q->pos.x == doctest::Approx(30.0f));
        CHECK(q->altura == doctest::Approx(p->altura));

        Inventory inv2(&data.itens);
        REQUIRE_MESSAGE(inv2.fromJson(loaded->inventario, &err), err);
        for (int k = 0; k < kEquipSlots; ++k) {
            const auto slot = static_cast<EquipSlot>(k);
            CHECK(inv2.equipped(slot).id == inv.equipped(slot).id);
        }
        CHECK(!inv2.equipped(EquipSlot::Arma).empty());
        CHECK(inv2.outfit().empty() == inv.outfit().empty());
        std::filesystem::remove(path);
    }
}

// Save antigo (10/12): sem nome, raça nem blocos "mundo"/"progressao". O Continuar
// não pode voltar ao menu: os campos ausentes migram para o padrão.
TEST_CASE("Save antigo sem nome e sem raça é migrado para os padrões") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    const Json j = Json::parse(R"({"versao":1,"posicao":[3,0,4],"yaw":0.5,"vida":50})");
    SaveData s = saveFromJson(j);
    CHECK(s.racaId.empty());
    CHECK(normalizeSave(s, data));
    CHECK(s.nomeJogador == "Viajante");
    CHECK(s.racaId == "humano");
    CHECK(s.seedMundo == data.cidade.mundo.seed);
    CHECK(s.posicao.x == doctest::Approx(3.0f));
    CHECK_FALSE(normalizeSave(s, data));  // já normalizado

    SaveData ruim = saveFromJson(Json::parse(R"({"jogador":{"nome":"Zé","raca":"inexistente"}})"));
    normalizeSave(ruim, data);
    CHECK(ruim.nomeJogador == "Zé");
    CHECK(ruim.racaId == "humano");
}
