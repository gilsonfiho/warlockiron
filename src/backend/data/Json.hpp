#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "core/Math.hpp"

namespace warlock {

using Json = nlohmann::json;

// Lê um arquivo JSON (UTF-8). Em caso de erro devolve false e preenche err.
bool loadJsonFile(const std::string& path, Json& out, std::string* err = nullptr);
bool saveJsonFile(const std::string& path, const Json& data, std::string* err = nullptr);

Vec3 readVec3(const Json& j, const Vec3& fallback = {});
Json writeVec3(const Vec3& v);

} // namespace warlock
