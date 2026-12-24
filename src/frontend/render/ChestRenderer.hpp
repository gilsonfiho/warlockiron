#pragma once

#include <string>

#include "core/Math.hpp"
#include "raylib.h"

namespace warlock::fe {

// [comercio] Baú no mapa: modelo (KayKit, CC0) com anel de luz e marcador flutuante.
class ChestRenderer {
public:
    ~ChestRenderer() { unload(); }
    void load(const std::string& assetsDir, Shader shader);
    void unload();
    void draw(const Vec3& pos, float tempo, bool destaque) const;

private:
    Model model_{};
    bool ok_ = false;
};

} // namespace warlock::fe
