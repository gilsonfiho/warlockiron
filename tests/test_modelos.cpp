#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace {
// Trecho JSON de um .glb (cabeçalho de 12 bytes, depois tamanho, tipo e o JSON).
nlohmann::json lerGlb(const std::filesystem::path& caminho) {
    std::ifstream f(caminho, std::ios::binary);
    unsigned char cab[20] = {};
    f.read(reinterpret_cast<char*>(cab), sizeof(cab));
    const std::uint32_t n = static_cast<std::uint32_t>(cab[12]) | (static_cast<std::uint32_t>(cab[13]) << 8) |
                            (static_cast<std::uint32_t>(cab[14]) << 16) | (static_cast<std::uint32_t>(cab[15]) << 24);
    std::string txt(n, ' ');
    f.read(txt.data(), static_cast<std::streamsize>(n));
    return nlohmann::json::parse(txt);
}
}  // namespace

// Peça sem pesos presa a um osso (galhada, chapéu, elmo) o raylib não anima: o corpo cai e ela
// fica no ar. tools/modelos/prender_pecas.py corrige o arquivo.
TEST_CASE("modelos animados não têm peça solta presa a um osso") {
    int vistos = 0;
    for (const auto& arq : std::filesystem::recursive_directory_iterator(std::string(WARLOCK_TEST_ASSETS) + "/models")) {
        if (arq.path().extension() != ".glb") continue;
        const nlohmann::json j = lerGlb(arq.path());
        if (!j.contains("skins")) continue;
        ++vistos;
        std::set<int> juntas;
        for (const auto& s : j["skins"]) {
            for (const auto& o : s["joints"]) juntas.insert(o.get<int>());
        }
        const auto& nos = j["nodes"];
        std::vector<int> pai(nos.size(), -1);
        for (size_t i = 0; i < nos.size(); ++i) {
            for (const auto& c : nos[i].value("children", nlohmann::json::array())) {
                pai[c.get<size_t>()] = static_cast<int>(i);
            }
        }
        for (size_t i = 0; i < nos.size(); ++i) {
            if (!nos[i].contains("mesh") || nos[i].contains("skin")) continue;
            int p = pai[i];
            while (p >= 0 && !juntas.count(p)) p = pai[static_cast<size_t>(p)];
            CAPTURE(arq.path().filename().string());
            CAPTURE(nos[i].value("name", std::string()));
            CHECK(p < 0);
        }
    }
    CHECK(vistos > 0);
}
