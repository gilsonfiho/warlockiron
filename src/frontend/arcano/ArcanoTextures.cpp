#include "arcano/ArcanoTextures.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "arcano/Glyphs.hpp"

namespace warlock::fe {
namespace {

constexpr float kTau = 6.28318530718f;

// Rasterizador mínimo de cobertura (0..1) com borda suavizada: traços,
// círculos e discos sem depender de ImageDrawLineEx (lento e serrilhado).
class Canvas {
public:
    explicit Canvas(int lado) : n_(lado), a_(static_cast<size_t>(lado) * static_cast<size_t>(lado), 0.0f) {}

    int lado() const { return n_; }

    void segment(Vector2 p, Vector2 q, float meia) {
        const float pad = meia + 1.5f;
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min(p.x, q.x) - pad)));
        const int x1 = std::min(n_ - 1, static_cast<int>(std::ceil(std::max(p.x, q.x) + pad)));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min(p.y, q.y) - pad)));
        const int y1 = std::min(n_ - 1, static_cast<int>(std::ceil(std::max(p.y, q.y) + pad)));
        const float dx = q.x - p.x, dy = q.y - p.y;
        const float len2 = std::max(1e-6f, dx * dx + dy * dy);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f - p.x;
                const float py = static_cast<float>(y) + 0.5f - p.y;
                const float t = std::clamp((px * dx + py * dy) / len2, 0.0f, 1.0f);
                const float ex = px - dx * t, ey = py - dy * t;
                cover(x, y, meia + 0.5f - std::sqrt(ex * ex + ey * ey));
            }
        }
    }

    void ring(Vector2 c, float r, float meia) {
        const int x0 = std::max(0, static_cast<int>(c.x - r - meia - 2));
        const int x1 = std::min(n_ - 1, static_cast<int>(c.x + r + meia + 2));
        const int y0 = std::max(0, static_cast<int>(c.y - r - meia - 2));
        const int y1 = std::min(n_ - 1, static_cast<int>(c.y + r + meia + 2));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f - c.x;
                const float py = static_cast<float>(y) + 0.5f - c.y;
                cover(x, y, meia + 0.5f - std::fabs(std::sqrt(px * px + py * py) - r));
            }
        }
    }

    void disc(Vector2 c, float r) {
        const int x0 = std::max(0, static_cast<int>(c.x - r - 2));
        const int x1 = std::min(n_ - 1, static_cast<int>(c.x + r + 2));
        const int y0 = std::max(0, static_cast<int>(c.y - r - 2));
        const int y1 = std::min(n_ - 1, static_cast<int>(c.y + r + 2));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f - c.x;
                const float py = static_cast<float>(y) + 0.5f - c.y;
                cover(x, y, r + 0.5f - std::sqrt(px * px + py * py));
            }
        }
    }

    // Glifo (traços 0..1) num quadrado de lado `lado` centrado em c, girado por ang.
    void glyph(const warlock::GlyphShape& g, Vector2 c, float lado, float ang, float meia) {
        const float ca = std::cos(ang), sa = std::sin(ang);
        auto map = [&](float u, float v) {
            const float x = (u - 0.5f) * lado, y = (v - 0.5f) * lado;
            return Vector2{c.x + x * ca - y * sa, c.y + x * sa + y * ca};
        };
        for (const warlock::GlyphStroke& s : g.tracos) segment(map(s.x0, s.y0), map(s.x1, s.y1), meia);
    }

    // Brilho: alfa = max(nítido, desfoque * ganho). Box blur separável (2 passes).
    void glow(int raio, float ganho) {
        std::vector<float> b = a_, tmp(a_.size());
        for (int pass = 0; pass < 2; ++pass) {
            blur1d(b, tmp, raio, true);
            blur1d(tmp, b, raio, false);
        }
        for (size_t i = 0; i < a_.size(); ++i) a_[i] = std::max(a_[i], std::min(1.0f, b[i] * ganho) * 0.75f);
    }

    Image toImage() const {
        Image img = GenImageColor(n_, n_, Color{255, 255, 255, 0});
        auto* px = static_cast<Color*>(img.data);
        for (size_t i = 0; i < a_.size(); ++i) {
            px[i] = Color{255, 255, 255, static_cast<unsigned char>(std::clamp(a_[i], 0.0f, 1.0f) * 255.0f)};
        }
        return img;
    }

    // Copia um canvas menor para uma célula do atlas.
    void blit(const Canvas& src, int ox, int oy) {
        for (int y = 0; y < src.n_; ++y) {
            for (int x = 0; x < src.n_; ++x) {
                a_[static_cast<size_t>(oy + y) * static_cast<size_t>(n_) + static_cast<size_t>(ox + x)] =
                    src.a_[static_cast<size_t>(y) * static_cast<size_t>(src.n_) + static_cast<size_t>(x)];
            }
        }
    }

    void scale(float k) {
        for (float& v : a_) v *= k;
    }

private:
    void cover(int x, int y, float d) {
        if (d <= 0.0f) return;
        float& v = a_[static_cast<size_t>(y) * static_cast<size_t>(n_) + static_cast<size_t>(x)];
        v = std::max(v, std::min(1.0f, d));
    }

    void blur1d(const std::vector<float>& in, std::vector<float>& out, int r, bool horizontal) const {
        const float inv = 1.0f / static_cast<float>(2 * r + 1);
        for (int j = 0; j < n_; ++j) {
            float acc = 0.0f;
            auto at = [&](int i) {
                i = std::clamp(i, 0, n_ - 1);
                return horizontal ? in[static_cast<size_t>(j) * static_cast<size_t>(n_) + static_cast<size_t>(i)]
                                  : in[static_cast<size_t>(i) * static_cast<size_t>(n_) + static_cast<size_t>(j)];
            };
            for (int i = -r; i <= r; ++i) acc += at(i);
            for (int i = 0; i < n_; ++i) {
                const size_t idx = horizontal ? static_cast<size_t>(j) * static_cast<size_t>(n_) + static_cast<size_t>(i)
                                              : static_cast<size_t>(i) * static_cast<size_t>(n_) + static_cast<size_t>(j);
                out[idx] = acc * inv;
                acc += at(i + r + 1) - at(i - r);
            }
        }
    }

    int n_;
    std::vector<float> a_;
};

Texture2D upload(const Canvas& c, bool mip) {
    Image img = c.toImage();
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    if (mip) {
        GenTextureMipmaps(&t);
        SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    } else {
        SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    }
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    return t;
}

} // namespace

void ArcanoTextures::build(int nGlifos, uint64_t seed) {
    unload();
    (void)nGlifos;
    const std::vector<GlyphShape> glifos = generateGlyphs(kCols * kRows, seed);

    // Atlas: cada célula tem moldura hexagonal tênue e o glifo.
    constexpr int cel = 128;
    Canvas at(kCols * cel);
    for (int i = 0; i < kCols * kRows; ++i) {
        Canvas c(cel);
        const float h = static_cast<float>(cel) * 0.5f;
        const float r = static_cast<float>(cel) * 0.46f;
        Canvas moldura(cel);
        for (int k = 0; k < 6; ++k) {
            const float a0 = kTau * static_cast<float>(k) / 6.0f + kTau / 12.0f;
            const float a1 = kTau * static_cast<float>(k + 1) / 6.0f + kTau / 12.0f;
            moldura.segment({h + std::cos(a0) * r, h + std::sin(a0) * r}, {h + std::cos(a1) * r, h + std::sin(a1) * r}, 1.0f);
        }
        moldura.scale(0.4f);
        c.blit(moldura, 0, 0);
        c.glyph(glifos[static_cast<size_t>(i)], {h, h}, static_cast<float>(cel) * 0.74f, 0.0f, 2.6f);
        at.blit(c, (i % kCols) * cel, (i / kCols) * cel);
    }
    at.glow(4, 2.2f);
    atlas = upload(at, true);

    // Anéis de runas: três variações (número de pontas e de glifos na coroa).
    constexpr int T = 768;
    const float C = T * 0.5f;
    const float W = static_cast<float>(T) / 512.0f;  // espessuras escritas para 512 px
    const int coroa[kVariantes] = {12, 16, 20};
    const int pontas[kVariantes] = {6, 5, 8};
    const int passo[kVariantes] = {2, 2, 3};
    const std::vector<GlyphShape> runas = generateGlyphs(24, seed ^ 0xA11CEULL);
    for (int v = 0; v < kVariantes; ++v) {
        // Externo: círculos, tiques e coroa de glifos (centro vazio).
        Canvas ex(T);
        ex.ring({C, C}, C * 0.97f, 2.6f * W);
        ex.ring({C, C}, C * 0.91f, 1.4f * W);
        ex.ring({C, C}, C * 0.64f, 2.0f * W);
        ex.ring({C, C}, C * 0.61f, 1.2f * W);
        for (int t = 0; t < 72; ++t) {
            const float a = kTau * static_cast<float>(t) / 72.0f;
            const bool grande = t % 6 == 0;
            const float r0 = C * (grande ? 0.91f : 0.93f);
            const float r1 = C * 0.97f;
            ex.segment({C + std::cos(a) * r0, C + std::sin(a) * r0}, {C + std::cos(a) * r1, C + std::sin(a) * r1},
                       (grande ? 1.8f : 1.1f) * W);
        }
        for (int i = 0; i < coroa[v]; ++i) {
            const float a = kTau * static_cast<float>(i) / static_cast<float>(coroa[v]);
            const float rr = C * 0.775f;
            ex.glyph(runas[static_cast<size_t>((i + v * 5) % 24)], {C + std::cos(a) * rr, C + std::sin(a) * rr}, C * 0.17f,
                     a + kTau * 0.25f, 1.9f * W);
        }
        ex.glow(static_cast<int>(7 * W), 2.0f);
        anelExterno[v] = upload(ex, true);

        // Interno: estrela {pontas/passo}, círculos e miolo de glifos.
        Canvas in(T);
        const float R = C * 0.9f;
        in.ring({C, C}, R, 2.4f * W);
        in.ring({C, C}, R * 0.45f, 1.8f * W);
        const int n = pontas[v];
        for (int i = 0; i < n; ++i) {
            const float a0 = kTau * static_cast<float>(i) / static_cast<float>(n) - kTau * 0.25f;
            const float a1 = kTau * static_cast<float>((i + passo[v]) % n) / static_cast<float>(n) - kTau * 0.25f;
            in.segment({C + std::cos(a0) * R, C + std::sin(a0) * R}, {C + std::cos(a1) * R, C + std::sin(a1) * R}, 1.8f * W);
            in.disc({C + std::cos(a0) * R, C + std::sin(a0) * R}, 4.5f * W);
        }
        for (int i = 0; i < n; ++i) {
            const float a = kTau * static_cast<float>(i) / static_cast<float>(n) - kTau * 0.25f +
                            kTau / (2.0f * static_cast<float>(n));
            const float rr = R * 0.7f;
            in.glyph(runas[static_cast<size_t>((i * 3 + v * 7 + 4) % 24)], {C + std::cos(a) * rr, C + std::sin(a) * rr},
                     C * 0.15f, a + kTau * 0.25f, 1.8f * W);
        }
        in.disc({C, C}, 7.0f * W);
        in.glow(static_cast<int>(7 * W), 2.0f);
        anelInterno[v] = upload(in, true);
    }

    Image dot = GenImageGradientRadial(64, 64, 0.0f, WHITE, BLANK);
    ponto = LoadTextureFromImage(dot);
    UnloadImage(dot);
    SetTextureFilter(ponto, TEXTURE_FILTER_BILINEAR);
}

void ArcanoTextures::unload() {
    if (!ready()) return;
    UnloadTexture(atlas);
    for (int v = 0; v < kVariantes; ++v) {
        UnloadTexture(anelExterno[v]);
        UnloadTexture(anelInterno[v]);
    }
    UnloadTexture(ponto);
    *this = ArcanoTextures{};
}

} // namespace warlock::fe
