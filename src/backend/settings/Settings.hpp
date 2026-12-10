#pragma once

#include <string>

#include "data/Json.hpp"

namespace warlock {

// Opções do jogador, salvas em config.json na pasta do usuário.
struct GameSettings {
    static constexpr float kVolumeMin = 0.0f;
    static constexpr float kVolumeMax = 1.0f;
    static constexpr float kSensMin = 0.2f;
    static constexpr float kSensMax = 3.0f;

    int versao = 1;
    float volume = 0.8f;        // volume geral, 0..1
    float volumeMusica = 0.7f;   // [audio] categorias, 0..1 (multiplicam o geral)
    float volumeAmbiente = 0.8f;
    float volumeEfeitos = 0.9f;
    float sensibilidade = 1.0f; // multiplicador da sensibilidade do mouse
    bool telaCheia = false;
    bool mostrarFps = false;

    // Garante valores dentro das faixas (arquivo editado à mão, versão antiga).
    void clamp();
};

Json settingsToJson(const GameSettings& s);
// Tolerante: campos ausentes ou com tipo errado ficam com o padrão.
GameSettings settingsFromJson(const Json& j);

// Se o arquivo não existir ou estiver corrompido, devolve false e deixa `out`
// com os padrões.
bool loadSettings(const std::string& path, GameSettings& out, std::string* err = nullptr);
bool saveSettings(const std::string& path, const GameSettings& s, std::string* err = nullptr);

} // namespace warlock
