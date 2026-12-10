#pragma once

#include <cstdint>

#include "raylib.h"

namespace warlock::fe {

// Texturas procedurais da camada arcana (nada de fonte ou imagem externa):
// atlas de glifos rúnicos, anéis de runas para o chão e um ponto de brilho.
// Os traços dos glifos vêm do backend (generateGlyphs); aqui só rasteriza.
struct ArcanoTextures {
    static constexpr int kCols = 8;
    static constexpr int kRows = 4;
    static constexpr int kVariantes = 3;

    Texture2D atlas{};                 // kCols x kRows glifos, branco com alfa
    Texture2D anelExterno[kVariantes]{};  // círculos, ticks e coroa de glifos (centro vazio)
    Texture2D anelInterno[kVariantes]{};  // estrela geométrica com miolo de glifos
    Texture2D ponto{};                 // brilho radial

    void build(int nGlifos, uint64_t seed);
    void unload();
    bool ready() const { return atlas.id != 0; }
};

} // namespace warlock::fe
