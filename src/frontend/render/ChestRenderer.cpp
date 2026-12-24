#include "render/ChestRenderer.hpp"

#include <cmath>

#include "Convert.hpp"
#include "rlgl.h"

namespace warlock::fe {

void ChestRenderer::load(const std::string& assetsDir, Shader shader) {
    unload();
    model_ = LoadModel((assetsDir + "/models/city/prop_chest.glb").c_str());
    ok_ = model_.meshCount > 0;
    if (ok_ && shader.id != 0) {
        for (int i = 0; i < model_.materialCount; ++i) model_.materials[i].shader = shader;
    }
}

void ChestRenderer::unload() {
    if (ok_) UnloadModel(model_);  // o shader é de quem passou
    ok_ = false;
}

void ChestRenderer::draw(const Vec3& pos, float tempo, bool destaque) const {
    const Vector3 p = toRl(pos);
    if (ok_) DrawModelEx(model_, p, Vector3{0, 1, 0}, 180.0f, Vector3{0.7f, 0.7f, 0.7f}, WHITE);  // frente para a calçada
    const Color cc{255, 196, 70, 255};
    const float pulso = 0.75f + 0.25f * std::sin(tempo * 2.5f);
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    DrawCircle3D(Vector3{p.x, p.y + 0.04f, p.z}, 1.0f, Vector3{1, 0, 0}, 90.0f, Fade(cc, (destaque ? 0.9f : 0.5f) * pulso));
    DrawCircle3D(Vector3{p.x, p.y + 0.05f, p.z}, 1.12f, Vector3{1, 0, 0}, 90.0f, Fade(cc, 0.3f * pulso));
    // Losango flutuando acima, para achar o baú de longe.
    const Vector3 m{p.x, p.y + 1.75f + 0.08f * std::sin(tempo * 2.0f), p.z};
    DrawCylinderEx(m, Vector3{m.x, m.y + 0.18f, m.z}, 0.11f, 0.0f, 4, Fade(cc, 0.8f));
    DrawCylinderEx(m, Vector3{m.x, m.y - 0.18f, m.z}, 0.11f, 0.0f, 4, Fade(cc, 0.6f));
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
}

} // namespace warlock::fe
