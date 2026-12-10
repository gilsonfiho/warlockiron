#pragma once

#include <map>
#include <random>
#include <string>
#include <vector>

#include "raylib.h"

#include "audio/AudioDefs.hpp"

namespace warlock::fe {

// [audio] Toca o que assets/data/audio.json descreve: trilha com crossfade,
// camadas de ambiente por distrito e efeitos (com volume e pan pela distância
// ao ouvinte). Sem dispositivo de áudio, tudo vira no-op e o jogo segue.
class AudioSystem {
public:
    struct Volumes {
        float musica = 1.0f;
        float ambiente = 1.0f;
        float efeitos = 1.0f;
    };

    // assetsDir: pasta assets/ (os caminhos do json são relativos a assets/audio).
    void load(const AudioDefs& defs, const std::string& assetsDir);
    void unload();
    bool ready() const { return ready_; }

    void setVolumes(const Volumes& v) { vol_ = v; }
    // Trilha alvo ("" = silêncio). Troca com crossfade.
    void playMusic(const std::string& id);
    // Distrito atual para as camadas de ambiente ("" = menu: só as globais).
    void setAmbience(const std::string& distrito, bool ligado);
    void update(float dt);

    // Ouvinte (câmera): posição e para onde aponta, para o pan dos efeitos.
    void setListener(Vector3 pos, Vector3 frente);
    // Efeito 2D (UI) ou no mundo (atenua pela distância).
    void play(const std::string& id, float ganho = 1.0f);
    void playAt(const std::string& id, Vector3 pos, float ganho = 1.0f);

    // [pilotar] Um som contínuo (motor): repete enquanto for pedido a cada frame,
    // com ganho e tom ajustáveis. id "" para.
    void setLoop(const std::string& id, float ganho = 1.0f, float tom = 1.0f);
    const AudioDefs& defs() const { return defs_; }

private:
    struct Track {
        Music music{};
        bool loaded = false;
        float base = 1.0f;  // volume do json
        float fade = 0.0f;  // 0..1, crossfade
    };
    struct Sfx {
        std::vector<Sound> variantes;
        // Cópias que dividem o buffer: o mesmo som pode tocar sobreposto.
        std::vector<std::vector<Sound>> aliases;
        std::vector<int> proximo;
        float volume = 1.0f;
        float variacaoTom = 0.0f;
        int ultimo = -1;
    };

    void playSfx(Sfx& s, float volume, float pan);
    static void updateStream(Track& t, float volume);

    AudioDefs defs_;
    bool ready_ = false;
    Volumes vol_;
    std::map<std::string, Track> musicas_;
    std::string musicaAlvo_;
    std::vector<Track> ambiente_;  // mesma ordem de defs_.ambiente
    std::string distrito_;
    bool ambienteLigado_ = false;
    std::map<std::string, Sfx> efeitos_;
    std::string loopId_;  // [pilotar]
    Vector3 ouvinte_{};
    Vector3 frente_{0, 0, 1};
    std::mt19937 rng_{0xA0D10u};
};

} // namespace warlock::fe
