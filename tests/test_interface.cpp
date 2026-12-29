#include <doctest/doctest.h>

#include <filesystem>

#include "core/Utf8.hpp"
#include "flow/ScreenFlow.hpp"
#include "player/PlayerName.hpp"
#include "save/SaveGame.hpp"
#include "save/SavePaths.hpp"
#include "settings/Settings.hpp"
#include "world/World.hpp"

using namespace warlock;
namespace fs = std::filesystem;

namespace {
std::string tempPath(const char* nome) { return (fs::temp_directory_path() / nome).string(); }
std::string utf8Of(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}
} // namespace

TEST_CASE("UTF-8: codifica, decodifica, conta e apaga letras acentuadas") {
    CHECK(utf8Encode(0xE7) == "ç");
    CHECK(utf8Encode('A') == "A");
    CHECK(utf8Encode(0x20AC) == "€");
    const std::string s = "Ação";
    CHECK(utf8Length(s) == 4);
    const auto cps = utf8Decode(s);
    REQUIRE(cps.size() == 4);
    CHECK(cps[1] == 0xE7);
    CHECK(cps[2] == 0xE3);
    std::string t = s;
    CHECK(utf8PopBack(t));
    CHECK(t == "Açã");
    CHECK(utf8PopBack(t));
    CHECK(t == "Aç");
    std::string vazio;
    CHECK_FALSE(utf8PopBack(vazio));
    CHECK(utf8Decode(std::string("\xC3")).front() == 0xFFFD);  // sequência cortada
}

TEST_CASE("Nome do personagem: normalização e validação") {
    CHECK(normalizeName("  Zé   da  Silva ") == "Zé da Silva");
    CHECK(validateName("Zé da Silva").ok);
    CHECK(validateName("Íris-7").ok);
    CHECK(validateName("O'Brien").ok);
    CHECK(validateName(kNomePadrao).ok);

    CHECK(validateName("").erro == NameError::Vazio);
    CHECK(validateName("A").erro == NameError::Curto);
    CHECK(validateName("Abcdefghijklmnopq").erro == NameError::Longo);  // 17 letras
    CHECK(validateName("Ação Ação Ação 1").ok);                       // 16 letras, 20 bytes
    CHECK(validateName("Neo@Matrix").erro == NameError::CaractereInvalido);
    CHECK(validateName("Neo€").erro == NameError::CaractereInvalido);  // fora do Latin-1
    CHECK_FALSE(validateName("").mensagem.empty());
}

TEST_CASE("Nome do personagem: digitação respeita limite e caracteres") {
    std::string nome;
    CHECK_FALSE(appendNameCodepoint(nome, ' '));  // não começa com espaço
    CHECK(appendNameCodepoint(nome, 0xC9));       // É
    CHECK(appendNameCodepoint(nome, 'v'));
    CHECK(appendNameCodepoint(nome, ' '));
    CHECK_FALSE(appendNameCodepoint(nome, ' '));  // sem espaço duplo
    CHECK_FALSE(appendNameCodepoint(nome, '#'));
    CHECK(nome == "Év ");
    while (appendNameCodepoint(nome, 0xE3)) {
    }
    CHECK(utf8Length(nome) == kNomeMaxLetras);
}

TEST_CASE("Opções: ida e volta em JSON e valores fora da faixa") {
    GameSettings s;
    s.volume = 0.35f;
    s.sensibilidade = 1.7f;
    s.telaCheia = true;
    s.mostrarFps = true;
    const std::string path = tempPath("warlock_test_config.json");
    std::string err;
    REQUIRE_MESSAGE(saveSettings(path, s, &err), err);
    GameSettings lido;
    REQUIRE(loadSettings(path, lido, &err));
    CHECK(lido.volume == doctest::Approx(0.35f));
    CHECK(lido.sensibilidade == doctest::Approx(1.7f));
    CHECK(lido.telaCheia);
    CHECK(lido.mostrarFps);
    fs::remove(path);

    const GameSettings ruim = settingsFromJson(
        Json{{"volume", 9.0}, {"sensibilidade_mouse", -1.0}, {"tela_cheia", "sim"}});
    CHECK(ruim.volume == doctest::Approx(GameSettings::kVolumeMax));
    CHECK(ruim.sensibilidade == doctest::Approx(GameSettings::kSensMin));
    CHECK_FALSE(ruim.telaCheia);  // tipo errado: mantém o padrão

    GameSettings padrao;
    CHECK_FALSE(loadSettings("nao_existe_config_123.json", padrao));
    CHECK(padrao.volume == doctest::Approx(GameSettings{}.volume));
}

TEST_CASE("Pasta de dados: usa a preferida ou cai no fallback") {
    const fs::path base = fs::temp_directory_path() / "warlock_test_dirs";
    fs::remove_all(base);
    const std::string preferida = utf8Of(base) + "/usuário/WarlockIron";
    const std::string fallback = utf8Of(base / "saves");
    CHECK(resolveDataDir(preferida, fallback) == preferida);
    CHECK(fs::is_directory(fs::u8path(preferida)));
    CHECK(resolveDataDir("", fallback) == fallback);
    CHECK(fs::is_directory(base / "saves"));
    CHECK(savePathIn("x") == "x/save.json");
    CHECK(configPathIn("x") == "x/config.json");
    fs::remove_all(base);
}

TEST_CASE("Save guarda o distrito atual e recria o jogador no mesmo seed") {
    GameData data;
    REQUIRE(data.loadAll(WARLOCK_TEST_ASSETS));
    World w(4242);
    w.setData(&data);
    w.spawnCharacter("Íris", "elfo", EntityKind::Player, {3, 0, 4}, 0.5f);
    SaveData s = captureSave(w, &data.faccoes);
    s.distritoAtual = "bosque_sintetico";
    const std::string path = tempPath("warlock_test_save_distrito.json");
    REQUIRE(writeSave(path, s));
    auto lido = readSave(path);
    REQUIRE(lido.has_value());
    CHECK(lido->distritoAtual == "bosque_sintetico");
    CHECK(lido->nomeJogador == "Íris");
    CHECK(validateName(lido->nomeJogador).ok);

    World w2(lido->seedMundo);
    w2.setData(&data);
    applySave(w2, *lido, &data.faccoes);
    CHECK(w2.seed() == 4242u);
    REQUIRE(w2.player());
    CHECK(w2.player()->racaId == "elfo");
    fs::remove(path);
}

TEST_CASE("Fluxo de telas: mapa abre do jogo e fecha com M ou Esc") {
    ScreenFlow f;
    CHECK_FALSE(f.handle(FlowEvent::Mapa));  // não abre no menu
    CHECK(f.handle(FlowEvent::Continuar));
    CHECK(f.handle(FlowEvent::Mapa));
    CHECK(f.current() == Screen::Mapa);
    CHECK(f.inGame());
    CHECK(f.simulationPaused());
    CHECK(f.handle(FlowEvent::Mapa));
    CHECK(f.current() == Screen::Jogo);
    CHECK(f.handle(FlowEvent::Mapa));
    CHECK(f.handle(FlowEvent::Voltar));
    CHECK(f.current() == Screen::Jogo);
}

TEST_CASE("Fluxo de telas: menu, criação, jogo, pausa e opções") {
    ScreenFlow f;
    CHECK(f.current() == Screen::MenuPrincipal);
    CHECK_FALSE(f.handle(FlowEvent::Voltar));  // Esc no menu não faz nada
    CHECK(f.handle(FlowEvent::AbrirOpcoes));
    CHECK(f.current() == Screen::Opcoes);
    CHECK_FALSE(f.inGame());
    CHECK(f.handle(FlowEvent::Voltar));
    CHECK(f.current() == Screen::MenuPrincipal);

    CHECK(f.handle(FlowEvent::NovoJogo));
    CHECK(f.current() == Screen::CriacaoPersonagem);
    CHECK(f.handle(FlowEvent::Voltar));
    CHECK(f.current() == Screen::MenuPrincipal);
    CHECK(f.handle(FlowEvent::NovoJogo));
    CHECK(f.handle(FlowEvent::Comecar));
    CHECK(f.current() == Screen::Jogo);
    CHECK(f.gameplayActive());
    CHECK_FALSE(f.simulationPaused());

    CHECK(f.handle(FlowEvent::Voltar));  // Esc abre a pausa
    CHECK(f.current() == Screen::Pausa);
    CHECK(f.inGame());
    CHECK(f.simulationPaused());
    CHECK_FALSE(f.gameplayActive());
    CHECK(f.handle(FlowEvent::AbrirOpcoes));
    CHECK(f.current() == Screen::Opcoes);
    CHECK(f.handle(FlowEvent::Voltar));
    CHECK(f.current() == Screen::Pausa);
    CHECK(f.handle(FlowEvent::Voltar));  // Esc na pausa volta ao jogo
    CHECK(f.current() == Screen::Jogo);

    CHECK(f.handle(FlowEvent::Voltar));
    CHECK(f.handle(FlowEvent::MenuPrincipal));
    CHECK(f.current() == Screen::MenuPrincipal);
    CHECK(f.stack().size() == 1);

    CHECK(f.handle(FlowEvent::Continuar));
    CHECK(f.current() == Screen::Jogo);
    CHECK_FALSE(f.handle(FlowEvent::NovoJogo));  // não vale dentro do jogo
    CHECK_FALSE(f.quitRequested());
    CHECK(f.handle(FlowEvent::Sair));
    CHECK(f.quitRequested());
}
