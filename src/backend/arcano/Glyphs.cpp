#include "arcano/Glyphs.hpp"

#include <algorithm>

#include "core/Random.hpp"

namespace warlock {
namespace {

// Pontos de uma grade 3x5 onde os traços podem ter início e fim.
constexpr float kGx[3] = {0.22f, 0.5f, 0.78f};
constexpr float kGy[5] = {0.14f, 0.32f, 0.5f, 0.68f, 0.86f};

GlyphStroke seg(float ax, float ay, float bx, float by) { return {ax, ay, bx, by}; }

} // namespace

std::vector<GlyphShape> generateGlyphs(int n, uint64_t seed) {
    Random rng(seed ^ 0x611F5ULL);
    std::vector<GlyphShape> out;
    out.reserve(static_cast<size_t>(std::max(0, n)));
    for (int g = 0; g < n; ++g) {
        GlyphShape s;
        const int estilo = rng.rangeInt(0, 3);
        // Haste central (quase todos os glifos têm).
        const bool haste = estilo != 2 || rng.chance(0.4f);
        if (haste) {
            const int a = rng.rangeInt(0, 1);
            const int b = rng.rangeInt(3, 4);
            s.tracos.push_back(seg(kGx[1], kGy[a], kGx[1], kGy[b]));
        }
        // Ramos angulares presos à haste ou à moldura.
        const int ramos = rng.rangeInt(2, 4);
        for (int i = 0; i < ramos; ++i) {
            const int lado = rng.chance(0.5f) ? 0 : 2;
            const int y0 = rng.rangeInt(0, 4);
            const int y1 = std::clamp(y0 + rng.rangeInt(-2, 2), 0, 4);
            const float ax = haste ? kGx[1] : kGx[2 - lado];
            s.tracos.push_back(seg(ax, kGy[y0], kGx[lado], kGy[y1]));
        }
        if (estilo == 0) {
            // Losango (olho) em volta do centro.
            const float r = 0.16f;
            s.tracos.push_back(seg(kGx[1], 0.5f - r, kGx[1] + r, 0.5f));
            s.tracos.push_back(seg(kGx[1] + r, 0.5f, kGx[1], 0.5f + r));
            s.tracos.push_back(seg(kGx[1], 0.5f + r, kGx[1] - r, 0.5f));
            s.tracos.push_back(seg(kGx[1] - r, 0.5f, kGx[1], 0.5f - r));
        } else if (estilo == 1) {
            // Barra horizontal com ponta.
            const int y = rng.rangeInt(1, 3);
            s.tracos.push_back(seg(kGx[0], kGy[y], kGx[2], kGy[y]));
        } else if (estilo == 3) {
            // Triângulo aberto.
            s.tracos.push_back(seg(kGx[0], kGy[3], kGx[1], kGy[0]));
            s.tracos.push_back(seg(kGx[1], kGy[0], kGx[2], kGy[3]));
        }
        // Ponto/tique solto.
        if (rng.chance(0.6f)) {
            const float px = rng.chance(0.5f) ? 0.1f : 0.9f;
            const float py = kGy[rng.rangeInt(0, 4)];
            s.tracos.push_back(seg(px, py - 0.03f, px, py + 0.03f));
        }
        out.push_back(std::move(s));
    }
    return out;
}

} // namespace warlock
