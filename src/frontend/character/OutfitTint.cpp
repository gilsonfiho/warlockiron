#include "character/OutfitTint.hpp"

#include <algorithm>

#include "rlgl.h"

namespace warlock::fe {

void tintOutfit(Model& m, const std::array<uint8_t, 3>& tinta) {
    // Multiplicar pela tinta não serve: o pano é escuro e só escureceria. A luminância do ponto escala a tinta.
    auto pinta = [&](unsigned char r, unsigned char g, unsigned char b, float base, float ganho) {
        const float lum = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
        const float k = std::min(1.0f, base + ganho * lum);
        return std::array<unsigned char, 3>{static_cast<unsigned char>(tinta[0] * k), static_cast<unsigned char>(tinta[1] * k),
                                            static_cast<unsigned char>(tinta[2] * k)};
    };
    for (int i = 0; i < m.materialCount; ++i) {
        Material& mat = m.materials[i];
        const Color em = mat.maps[MATERIAL_MAP_EMISSION].color;
        if (em.r + em.g + em.b > 60) continue;
        Texture2D& tex = mat.maps[MATERIAL_MAP_DIFFUSE].texture;
        if (tex.id > 0 && tex.id != rlGetTextureIdDefault()) {
            Image img = LoadImageFromTexture(tex);
            if (img.data) {
                ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
                unsigned char* px = static_cast<unsigned char*>(img.data);
                for (int n = 0; n < img.width * img.height; ++n) {
                    const auto c = pinta(px[n * 4], px[n * 4 + 1], px[n * 4 + 2], 0.45f, 0.9f);
                    px[n * 4] = c[0];
                    px[n * 4 + 1] = c[1];
                    px[n * 4 + 2] = c[2];
                }
                const Texture2D nova = LoadTextureFromImage(img);
                if (nova.id > 0) {
                    UnloadTexture(tex);
                    tex = nova;
                }
            }
            UnloadImage(img);
        } else {
            // Peça de cor lisa: cada material guarda o próprio tom (borracha escura, metal claro).
            Color& cor = mat.maps[MATERIAL_MAP_DIFFUSE].color;
            const auto c = pinta(cor.r, cor.g, cor.b, 0.22f, 1.1f);
            cor = Color{c[0], c[1], c[2], 255};
        }
    }
}

} // namespace warlock::fe
