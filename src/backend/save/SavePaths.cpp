#include "save/SavePaths.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <utility>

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

std::string toUtf8(const fs::path& p) {
#if defined(__cpp_char8_t)
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
#else
    return p.u8string();
#endif
}
} // namespace

std::string userDataDir() {
#if defined(_WIN32)
    // _wgetenv preserva acentos no nome do usuário (getenv usaria a página de código).
    const wchar_t* appdata = _wgetenv(L"APPDATA");
    if (!appdata || !*appdata) return {};
    return toUtf8(fs::path(appdata) / L"WarlockIron");
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME"); home && *home) {
        return std::string(home) + "/Library/Application Support/WarlockIron";
    }
    return {};
#else
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) {
        return std::string(xdg) + "/warlockiron";
    }
    if (const char* home = std::getenv("HOME"); home && *home) {
        return std::string(home) + "/.local/share/warlockiron";
    }
    return {};
#endif
}

bool ensureDirectory(const std::string& utf8Path) {
    if (utf8Path.empty()) return false;
    std::error_code ec;
    const fs::path p = toPath(utf8Path);
    fs::create_directories(p, ec);
    return fs::is_directory(p, ec);
}

std::string resolveDataDir(const std::string& preferida, const std::string& fallback) {
    if (ensureDirectory(preferida)) return preferida;
    ensureDirectory(fallback);
    return fallback;
}

std::vector<std::string> listarSaves(const std::string& dir) {
    std::vector<std::pair<fs::file_time_type, std::string>> achados;
    std::error_code ec;
    for (fs::directory_iterator it(toPath(dir), ec), fim; !ec && it != fim; it.increment(ec)) {
        const std::string nome = toUtf8(it->path().filename());
        const bool numerado = nome.size() > 10 && nome.compare(0, 5, "save-") == 0 &&
                              nome.compare(nome.size() - 5, 5, ".json") == 0 &&
                              nome.find_first_not_of("0123456789", 5) == nome.size() - 5;
        if (nome != "save.json" && !numerado) continue;
        std::error_code erroData;
        achados.emplace_back(it->last_write_time(erroData), dir + "/" + nome);
    }
    std::sort(achados.begin(), achados.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::string> saves;
    for (auto& a : achados) saves.push_back(std::move(a.second));
    return saves;
}

std::string novoSavePath(const std::string& dir) {
    std::string path = savePathIn(dir);
    std::error_code ec;
    for (int n = 2; fs::exists(toPath(path), ec); ++n) path = dir + "/save-" + std::to_string(n) + ".json";
    return path;
}

} // namespace warlock
