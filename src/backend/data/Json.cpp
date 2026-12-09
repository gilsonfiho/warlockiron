#include "data/Json.hpp"

#include <filesystem>
#include <fstream>

namespace warlock {
namespace fs = std::filesystem;

namespace {
fs::path toPath(const std::string& utf8) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return fs::u8path(utf8);
#endif
}
} // namespace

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
