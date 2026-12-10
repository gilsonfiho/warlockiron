#include "data/Json.hpp"

#include <filesystem>
#include <fstream>

namespace warlock {
namespace fs = std::filesystem;

namespace {
bool isValidUtf8(const std::string& s) {
    size_t i = 0;
    while (i < s.size()) {
        const auto c = static_cast<unsigned char>(s[i]);
        size_t extra = 0;
        if (c < 0x80) extra = 0;
        else if ((c & 0xE0) == 0xC0) extra = 1;
        else if ((c & 0xF0) == 0xE0) extra = 2;
        else if ((c & 0xF8) == 0xF0) extra = 3;
        else return false;
        if (i + extra >= s.size()) return false;  // sequência cortada no fim
        for (size_t k = 1; k <= extra; ++k) {
            if ((static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) return false;
        }
        i += extra + 1;
    }
    return true;
}

fs::path toPath(const std::string& utf8) {
    // Caminhos vindos da raylib no Windows (GetApplicationDirectory) chegam na
    // página de código do sistema, não em UTF-8 (ex.: "Área de Trabalho").
    // Nesse caso, usa a conversão nativa em vez de lançar exceção.
    if (!isValidUtf8(utf8)) return fs::path(utf8);
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return fs::u8path(utf8);
#endif
}
} // namespace

fs::path pathFromUtf8(const std::string& utf8) { return toPath(utf8); }

std::string pathToUtf8(const fs::path& p) {
#if defined(__cpp_char8_t)
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
#else
    return p.u8string();
#endif
}

bool loadJsonFile(const std::string& path, Json& out, std::string* err) {
    std::ifstream in(toPath(path), std::ios::binary);
    if (!in) {
        if (err) *err = "não foi possível abrir " + path;
        return false;
    }
    try {
        out = Json::parse(in, nullptr, true, /*ignore_comments=*/true);
    } catch (const std::exception& e) {
        if (err) *err = path + ": " + e.what();
        return false;
    }
    return true;
}

bool saveJsonFile(const std::string& path, const Json& data, std::string* err) {
    const fs::path p = toPath(path);
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    // Escreve num temporário e renomeia, para não corromper o save se o jogo fechar no meio.
    const fs::path tmp = p.string() + ".tmp";
    {
        std::ofstream outFile(tmp, std::ios::binary | std::ios::trunc);
        if (!outFile) {
            if (err) *err = "não foi possível escrever " + path;
            return false;
        }
        outFile << data.dump(2);
        if (!outFile) {
            if (err) *err = "falha ao gravar " + path;
            return false;
        }
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::remove(p, ec);
        fs::rename(tmp, p, ec);
    }
    if (ec) {
        if (err) *err = "falha ao substituir " + path + ": " + ec.message();
        return false;
    }
    return true;
}

Vec3 readVec3(const Json& j, const Vec3& fallback) {
    if (j.is_array() && j.size() >= 3) {
        return {j[0].get<float>(), j[1].get<float>(), j[2].get<float>()};
    }
    if (j.is_object()) {
        return {j.value("x", fallback.x), j.value("y", fallback.y), j.value("z", fallback.z)};
    }
    return fallback;
}

Json writeVec3(const Vec3& v) { return Json::array({v.x, v.y, v.z}); }

} // namespace warlock
