#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "core/Math.hpp"

namespace warlock {

using Json = nlohmann::json;

// Lê um arquivo JSON (UTF-8). Em caso de erro devolve false e preenche err.
bool loadJsonFile(const std::string& path, Json& out, std::string* err = nullptr);
bool saveJsonFile(const std::string& path, const Json& data, std::string* err = nullptr);

// Caminho de arquivo a partir de texto UTF-8 (ou da página de código local,
// se o texto não for UTF-8 válido) e de volta para UTF-8.
std::filesystem::path pathFromUtf8(const std::string& utf8);
std::string pathToUtf8(const std::filesystem::path& p);

Vec3 readVec3(const Json& j, const Vec3& fallback = {});
Json writeVec3(const Vec3& v);

} // namespace warlock
