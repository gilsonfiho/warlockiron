#include "Assets.hpp"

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

Font loadUiFont(const std::string& ttfPath, int baseSize) {
    if (!FileExists(ttfPath.c_str())) return GetFontDefault();

    // ASCII + Latin-1 (á, ç, ã, õ, é...) + pontuação tipográfica comum.
    std::vector<int> codepoints;
    for (int c = 32; c <= 255; ++c) codepoints.push_back(c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC}) {
        codepoints.push_back(c);
    }
    Font font = LoadFontEx(ttfPath.c_str(), baseSize, codepoints.data(),
                           static_cast<int>(codepoints.size()));
    if (font.texture.id == 0) return GetFontDefault();
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return font;
}

void drawText(const Font& font, const char* text, float x, float y, float size, Color color) {
    DrawTextEx(font, text, Vector2{x, y}, size, size * 0.04f, color);
}

Vector2 measureText(const Font& font, const char* text, float size) {
    return MeasureTextEx(font, text, size, size * 0.04f);
}

} // namespace warlock::fe
