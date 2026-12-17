#include "save/SavePaths.hpp"

#include <cstdlib>
#include <filesystem>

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

} // namespace warlock
