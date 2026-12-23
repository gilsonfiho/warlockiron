#include "Assets.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace warlock::fe {

std::string findAssetsDir(const char* sourceAssetsFallback) {
    const std::string exeDir = GetApplicationDirectory();
    const std::string candidates[] = {
        exeDir + "assets",
        exeDir + "../Resources/assets",  // bundle .app do macOS
        std::string(GetWorkingDirectory()) + "/assets",
        sourceAssetsFallback ? std::string(sourceAssetsFallback) : std::string(),
    };
    for (const auto& c : candidates) {
        if (!c.empty() && DirectoryExists(c.c_str())) return c;
    }
    return "assets";
}

namespace {

// A raylib só tem um atlas por fonte: desenhar um atlas de 64 px em 12-16 px
// sem mipmap come partes das letras. Por isso cada tamanho usado na tela ganha
// seu próprio atlas, gerado na primeira vez e guardado até unloadUiFont.
struct UiFontSource {
    std::string path;
    std::map<int, Font> sizes;  // tamanho em px -> atlas
};

std::map<unsigned int, UiFontSource>& uiFonts() {  // chave: textura da fonte base
    static std::map<unsigned int, UiFontSource> fonts;
    return fonts;
}

Font loadAtlas(const std::string& ttfPath, int size) {
    // ASCII + Latin-1 (á, ç, ã, õ, é...) + pontuação tipográfica comum.
    std::vector<int> codepoints;
    for (int c = 32; c <= 255; ++c) codepoints.push_back(c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC}) {
        codepoints.push_back(c);
    }
    Font font = LoadFontEx(ttfPath.c_str(), size, codepoints.data(), static_cast<int>(codepoints.size()));
    if (font.texture.id != 0) SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}

float spacingFor(float size) { return size * 0.04f; }

// Abaixo disso a Rajdhani deixa de ser legível. Vale para desenho e medida,
// para quebras de linha e centralização continuarem batendo.
constexpr float kTamanhoMinimo = 15.0f;
float legivel(float size) { return size < kTamanhoMinimo ? kTamanhoMinimo : size; }

// Avanço de um glifo em pixels inteiros. Arredondar cada avanço (e não a
// posição acumulada) deixa o espaço entre as letras sempre igual.
float avancoEmPixels(const Font& font, int codepoint, float size) {
    const int g = GetGlyphIndex(font, codepoint);
    const int avanco = font.glyphs[g].advanceX;
    const float largura = avanco != 0 ? static_cast<float>(avanco) : font.recs[g].width;
    return std::round(largura * size / static_cast<float>(font.baseSize) + spacingFor(size));
}

} // namespace

Font loadUiFont(const std::string& ttfPath, int baseSize) {
    if (!FileExists(ttfPath.c_str())) return GetFontDefault();
    const Font font = loadAtlas(ttfPath, baseSize);
    if (font.texture.id == 0 || font.texture.id == GetFontDefault().texture.id) return GetFontDefault();
    uiFonts()[font.texture.id] = UiFontSource{ttfPath, {}};
    return font;
}

void unloadUiFont(Font& font) {
    const auto it = uiFonts().find(font.texture.id);
    if (it != uiFonts().end()) {
        for (auto& [px, atlas] : it->second.sizes) UnloadFont(atlas);
        uiFonts().erase(it);
        UnloadFont(font);
    }
    font = Font{};
}

void drawText(const Font& font, const char* text, float x, float y, float size, Color color) {
    size = legivel(size);
    const int px = static_cast<int>(std::lround(size));
    const auto it = uiFonts().find(font.texture.id);
    if (it == uiFonts().end() || px <= 0 || px >= font.baseSize) {
        DrawTextEx(font, text, Vector2{std::round(x), std::round(y)}, size, spacingFor(size), color);
        return;
    }
    auto found = it->second.sizes.find(px);
    if (found == it->second.sizes.end()) {
        const Font novo = loadAtlas(it->second.path, px);
        if (novo.texture.id == 0 || novo.texture.id == GetFontDefault().texture.id) {
            DrawTextEx(font, text, Vector2{std::round(x), std::round(y)}, size, spacingFor(size), color);
            return;
        }
        found = it->second.sizes.emplace(px, novo).first;
    }
    const Font& atlas = found->second;

    // Cada glifo é desenhado 1:1 (sem escala) em posição inteira.
    float penX = std::round(x);
    float penY = std::round(y);
    for (int i = 0; text[i] != '\0';) {
        int bytes = 0;
        const int cp = GetCodepointNext(&text[i], &bytes);
        i += bytes;
        if (cp == '\n') {
            penX = std::round(x);
            penY += static_cast<float>(px) + 2.0f;  // entrelinha padrão da raylib
            continue;
        }
        if (cp != ' ' && cp != '\t') {
            DrawTextCodepoint(atlas, cp, Vector2{penX, penY}, static_cast<float>(px), color);
        }
        penX += avancoEmPixels(font, cp, size);
    }
}

Vector2 measureText(const Font& font, const char* text, float size) {
    size = legivel(size);
    if (uiFonts().find(font.texture.id) == uiFonts().end() || std::lround(size) >= font.baseSize) {
        return MeasureTextEx(font, text, size, spacingFor(size));
    }
    // Mesma conta do drawText, para centralização e quebra de linha baterem.
    float linha = 0.0f;
    Vector2 total{0.0f, std::round(size)};
    for (int i = 0; text[i] != '\0';) {
        int bytes = 0;
        const int cp = GetCodepointNext(&text[i], &bytes);
        i += bytes;
        if (cp == '\n') {
            linha = 0.0f;
            total.y += std::round(size) + 2.0f;
            continue;
        }
        linha += avancoEmPixels(font, cp, size);
        total.x = std::max(total.x, linha);
    }
    return total;
}

} // namespace warlock::fe
