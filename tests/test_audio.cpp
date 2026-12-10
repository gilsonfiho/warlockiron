#include <doctest/doctest.h>

#include <filesystem>

#include "audio/AudioDefs.hpp"
#include "settings/Settings.hpp"

using namespace warlock;
namespace fs = std::filesystem;

TEST_CASE("audio.json do jogo: trilhas por distrito e arquivos existentes") {
    AudioDefs d;
    std::string err;
    REQUIRE(d.loadFromFile(std::string(WARLOCK_TEST_ASSETS) + "/data/audio.json", &err));
    CHECK(d.musicas.count(d.musicaMenu) == 1);
    for (const char* distrito : {"centro_neon", "zona_industrial", "bosque_sintetico"}) {
        CHECK(d.musicas.count(d.musicaDoDistrito(distrito)) == 1);
        CHECK(d.efeitos.count(d.passos.pick(distrito)) == 1);
    }
    CHECK(d.musicaDoDistrito("nao_existe") == d.musicaPadrao);
    CHECK_FALSE(d.ambiente.empty());

    // Todo arquivo citado existe em assets/audio.
    const fs::path base = pathFromUtf8(std::string(WARLOCK_TEST_ASSETS) + "/audio");
    for (const auto& [id, m] : d.musicas) CHECK_MESSAGE(fs::exists(base / m.arquivo), m.arquivo);
    for (const AmbientDef& a : d.ambiente) CHECK_MESSAGE(fs::exists(base / a.arquivo), a.arquivo);
    for (const auto& [id, s] : d.efeitos) {
        for (const std::string& f : s.arquivos) CHECK_MESSAGE(fs::exists(base / f), f);
    }
    // Toda escolha aponta para um efeito declarado.
    for (const SfxChoice* c : {&d.passos, &d.acertoArma, &d.acertoGolpe, &d.golpeNoAr, &d.morte, &d.equipar}) {
        CHECK(d.efeitos.count(c->padrao) == 1);
        for (const auto& [k, ef] : c->porChave) CHECK_MESSAGE(d.efeitos.count(ef) == 1, ef);
    }
}

TEST_CASE("audio: som do acerto vem da arma, depois do golpe, depois do padrão") {
    AudioDefs d;
    REQUIRE(d.loadFromJson(Json::parse(R"({
        "efeitos": {"soco": {"arquivos": ["a.ogg"]}, "chute": {"arquivos": ["b.ogg"]}, "lamina": {"arquivos": ["c.ogg"]}},
        "acertos": {"padrao": "soco", "armas": {"lamina_runica": "lamina"}, "golpes": {"chute": "chute"}}
    })")));
    CHECK(d.somDoAcerto("lamina_runica", "chute") == "lamina");
    CHECK(d.somDoAcerto("punhos", "chute") == "chute");
    CHECK(d.somDoAcerto("punhos", "soco") == "soco");
    CHECK(d.somDoAcerto("", "") == "soco");
}

TEST_CASE("audio: json ruim não derruba, ambiente filtra por distrito") {
    AudioDefs d;
    CHECK_FALSE(d.loadFromJson(Json::array()));
    REQUIRE(d.loadFromJson(Json::parse(R"({
        "transicao_musica": -3, "efeitos": {"x": {"arquivos": [], "volume": 9}},
        "ambiente": [{"id": "chuva", "arquivo": "c.ogg"}, {"id": "zumbido", "arquivo": "z.ogg", "distritos": ["centro_neon"]}]
    })")));
    CHECK(d.transicaoMusica == 0.0f);
    CHECK(d.efeitos.empty());  // efeito sem arquivo é ignorado
    REQUIRE(d.ambiente.size() == 2);
    CHECK(d.ambiente[0].tocaEm("bosque_sintetico"));
    CHECK(d.ambiente[1].tocaEm("centro_neon"));
    CHECK_FALSE(d.ambiente[1].tocaEm("bosque_sintetico"));
}

TEST_CASE("opções: volumes por categoria são salvos e limitados") {
    GameSettings s;
    s.volumeMusica = 0.25f;
    s.volumeAmbiente = 2.0f;
    s.volumeEfeitos = -1.0f;
    s.clamp();
    const GameSettings r = settingsFromJson(settingsToJson(s));
    CHECK(r.volumeMusica == doctest::Approx(0.25f));
    CHECK(r.volumeAmbiente == doctest::Approx(1.0f));
    CHECK(r.volumeEfeitos == doctest::Approx(0.0f));
    // Config antiga, sem os campos novos: ficam os padrões.
    const GameSettings antigo = settingsFromJson(Json{{"volume", 0.5f}});
    CHECK(antigo.volumeMusica == doctest::Approx(GameSettings{}.volumeMusica));
}
