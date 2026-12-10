#pragma once

#include <cstdint>
#include <vector>

namespace warlock {

// Traço de um glifo, em coordenadas 0..1 (x para a direita, y para baixo).
struct GlyphStroke {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

struct GlyphShape {
    std::vector<GlyphStroke> tracos;
};

// Gera `n` glifos rúnicos inventados (hastes, ramos angulares e losangos) a
// partir do seed: mesmo seed, mesmos glifos. Sem fonte nenhuma; o frontend
// só rasteriza os traços numa textura.
std::vector<GlyphShape> generateGlyphs(int n, uint64_t seed);

} // namespace warlock
