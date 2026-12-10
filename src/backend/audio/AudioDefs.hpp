#pragma once

#include <map>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// Mapa de sons lido de assets/data/audio.json (issue #11). Só dados: quem toca
// é o frontend (fe::AudioSystem). Caminhos relativos a assets/audio.
struct MusicDef {
    std::string arquivo;
    float volume = 1.0f;
};

struct AmbientDef {
    std::string id;
    std::string arquivo;
    float volume = 1.0f;
    std::vector<std::string> distritos;  // vazio = toca em todos

    bool tocaEm(const std::string& distrito) const;
};

struct SfxDef {
    std::vector<std::string> arquivos;  // sorteia um a cada vez
    float volume = 1.0f;
    float variacaoTom = 0.0f;  // tom sorteado em 1 ± variacaoTom
};

// Escolha de efeito por chave (arma, golpe, raça, distrito) com padrão.
struct SfxChoice {
    std::string padrao;
    std::map<std::string, std::string> porChave;

    // Primeira chave não vazia que tiver entrada; senão o padrão.
    const std::string& pick(const std::string& a, const std::string& b = {}) const;
};

struct AudioDefs {
    float transicaoMusica = 2.5f;  // segundos de crossfade entre trilhas
    float distanciaMaxima = 28.0f; // efeitos no mundo além disso não tocam
    std::map<std::string, MusicDef> musicas;
    std::string musicaMenu;
    std::string musicaPadrao;
    std::map<std::string, std::string> musicaDistritos;
    std::vector<AmbientDef> ambiente;
    std::map<std::string, SfxDef> efeitos;
    SfxChoice passos;      // por distrito
    SfxChoice acertoArma;  // por arma do atacante
    SfxChoice acertoGolpe; // por golpe (quando a arma não tem som próprio)
    SfxChoice golpeNoAr;   // movimento do golpe, por arma
    SfxChoice morte;       // por raça
    SfxChoice equipar;     // por arma

    // Trilha do distrito (ou a padrão, se o distrito não tiver uma).
    const std::string& musicaDoDistrito(const std::string& distrito) const;
    // Som do acerto: arma do atacante > golpe > padrão.
    const std::string& somDoAcerto(const std::string& arma, const std::string& golpe) const;

    bool loadFromJson(const Json& j, std::string* err = nullptr);
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
};

} // namespace warlock
