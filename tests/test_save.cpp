#include <doctest/doctest.h>

#include <filesystem>

#include "save/SaveGame.hpp"
#include "world/World.hpp"

using namespace warlock;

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
