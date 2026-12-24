#include "ui/CharacterPreview.hpp"

#include <algorithm>
#include <cmath>

#include "character/CharacterRenderer.hpp"
#include "ui/ItemIcons.hpp"

namespace warlock::fe::ui {

namespace {
// Mesma luz das miniaturas (ItemIcons), com o `emissive` de CharacterRenderer: 0..1+ = quanto a peça brilha.
const char* kFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float emissive;
out vec4 finalColor;
void main() {
    vec4 tex = texture(texture0, fragTexCoord);
    vec3 vc = fragColor.a < 0.5 ? vec3(1.0) : fragColor.rgb;
    vec3 base = tex.rgb * colDiffuse.rgb * vc;
    vec3 n = normalize(fragNormal);
    float key = max(dot(n, normalize(vec3(-0.45, 0.75, 0.55))), 0.0);
    float fill = max(dot(n, normalize(vec3(0.7, -0.1, 0.5))), 0.0);
    float rim = pow(1.0 - max(n.z, 0.0), 2.5);
    vec3 col = base * (0.34 + 0.85 * key + 0.25 * fill) + vec3(0.30, 0.65, 1.0) * vc * rim * 0.22 + base * emissive * 0.8;
    finalColor = vec4(col, 1.0);
}
)";
} // namespace

void CharacterPreview::unload() {
    if (rt_.id > 0) UnloadRenderTexture(rt_);
    rt_ = RenderTexture2D{};
    if (shader_.id > 0) UnloadShader(shader_);
    shader_ = Shader{};
    shaderTentado_ = false;
}

void CharacterPreview::render(CharacterRenderer& personagens, const std::string& racaId, float altura, const Outfit& vestes,
                              float yaw, float tempo, int largura, int alturaTex, bool correndo) {
    if (largura < 8 || alturaTex < 8) return;
    if (!shaderTentado_) {
        shaderTentado_ = true;
        shader_ = LoadShaderFromMemory(kStudioVertexShader, kFs);
    }
    if (rt_.id == 0 || rt_.texture.width != largura || rt_.texture.height != alturaTex) {
        if (rt_.id > 0) UnloadRenderTexture(rt_);
        rt_ = LoadRenderTexture(largura, alturaTex);
        if (rt_.id == 0) return;
        SetTextureFilter(rt_.texture, TEXTURE_FILTER_BILINEAR);
    }
    // Enquadra pela altura (com sobra para capacete e antenas) ou pela largura, o que pedir mais distância.
    const float meiaAltura = altura * 0.60f;
    const float meiaLargura = std::max(altura * 0.36f, personagens.previewHalfWidth(racaId));
    const float aspecto = static_cast<float>(largura) / static_cast<float>(alturaTex);
    const float tg = std::tan(28.0f * 0.5f * DEG2RAD);
    const float dist = std::max(meiaAltura / tg, meiaLargura / (tg * aspecto)) + meiaLargura * 0.8f;
    Camera3D cam{};
    cam.fovy = 28.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    // O chão fica sempre na mesma linha da tela (a do pedestal), seja o corpo alto ou baixo.
    const float alvo = tg * dist * kChaoPrevia;
    cam.target = Vector3{0.0f, alvo, 0.0f};
    cam.position = Vector3{0.0f, alvo + altura * 0.10f, dist};

    const Shader anterior = personagens.shader();
    if (shader_.id > 0) personagens.setShader(shader_);
    BeginTextureMode(rt_);
    ClearBackground(BLANK);
    BeginMode3D(cam);
    personagens.drawPreview(racaId, Vector3{0.0f, 0.0f, 0.0f}, yaw, tempo, &vestes, correndo);
    EndMode3D();
    EndTextureMode();
    personagens.setShader(anterior);
}

} // namespace warlock::fe::ui
