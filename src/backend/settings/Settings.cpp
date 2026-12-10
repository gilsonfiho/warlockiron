#include "settings/Settings.hpp"

#include "core/Math.hpp"

namespace warlock {
namespace {
template <typename T>
T readOr(const Json& j, const char* key, T fallback) {
    if (!j.is_object()) return fallback;
    const auto it = j.find(key);
    if (it == j.end()) return fallback;
    try {
        return it->get<T>();
    } catch (const std::exception&) {
        return fallback;
    }
}
} // namespace

void GameSettings::clamp() {
    volume = clampf(volume, kVolumeMin, kVolumeMax);
    volumeMusica = clampf(volumeMusica, kVolumeMin, kVolumeMax);
    volumeAmbiente = clampf(volumeAmbiente, kVolumeMin, kVolumeMax);
    volumeEfeitos = clampf(volumeEfeitos, kVolumeMin, kVolumeMax);
    sensibilidade = clampf(sensibilidade, kSensMin, kSensMax);
}

Json settingsToJson(const GameSettings& s) {
    return Json{
        {"versao", s.versao},
        {"volume", s.volume},
        {"volume_musica", s.volumeMusica},
        {"volume_ambiente", s.volumeAmbiente},
        {"volume_efeitos", s.volumeEfeitos},
        {"sensibilidade_mouse", s.sensibilidade},
        {"tela_cheia", s.telaCheia},
        {"mostrar_fps", s.mostrarFps},
    };
}

GameSettings settingsFromJson(const Json& j) {
    GameSettings s;
    s.versao = readOr(j, "versao", s.versao);
    s.volume = readOr(j, "volume", s.volume);
    s.volumeMusica = readOr(j, "volume_musica", s.volumeMusica);
    s.volumeAmbiente = readOr(j, "volume_ambiente", s.volumeAmbiente);
    s.volumeEfeitos = readOr(j, "volume_efeitos", s.volumeEfeitos);
    s.sensibilidade = readOr(j, "sensibilidade_mouse", s.sensibilidade);
    s.telaCheia = readOr(j, "tela_cheia", s.telaCheia);
    s.mostrarFps = readOr(j, "mostrar_fps", s.mostrarFps);
    s.clamp();
    return s;
}

bool loadSettings(const std::string& path, GameSettings& out, std::string* err) {
    Json j;
    if (!loadJsonFile(path, j, err)) {
        out = GameSettings{};
        return false;
    }
    out = settingsFromJson(j);
    return true;
}

bool saveSettings(const std::string& path, const GameSettings& s, std::string* err) {
    GameSettings c = s;
    c.clamp();
    return saveJsonFile(path, settingsToJson(c), err);
}

} // namespace warlock
