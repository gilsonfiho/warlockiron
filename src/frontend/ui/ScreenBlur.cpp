#include "ui/ScreenBlur.hpp"

#include <algorithm>

namespace warlock::fe::ui {
namespace {
const char* kBlurFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 texel;
uniform float raio;
out vec4 finalColor;
void main() {
    vec4 soma = vec4(0.0);
    float peso = 0.0;
    for (int x = -4; x <= 4; ++x) {
        for (int y = -4; y <= 4; ++y) {
            float w = exp(-float(x * x + y * y) / 14.0);
            soma += texture(texture0, fragTexCoord + vec2(x, y) * texel * raio) * w;
            peso += w;
        }
    }
    finalColor = vec4((soma / peso).rgb, 1.0) * colDiffuse * fragColor;
}
)";

void unloadRt(RenderTexture2D& rt) {
    if (rt.id != 0) UnloadRenderTexture(rt);
    rt = RenderTexture2D{};
}
} // namespace

ScreenBlur::~ScreenBlur() { unload(); }

void ScreenBlur::load() {
    if (loaded_) return;
    shader_ = LoadShaderFromMemory(nullptr, kBlurFs);
    texelLoc_ = GetShaderLocation(shader_, "texel");
    raioLoc_ = GetShaderLocation(shader_, "raio");
    loaded_ = true;
}

void ScreenBlur::unload() {
    if (!loaded_) return;
    unloadRt(scene_);
    unloadRt(a_);
    unloadRt(b_);
    UnloadShader(shader_);
    w_ = h_ = 0;
    loaded_ = false;
    captured_ = false;
}

void ScreenBlur::ensureSize() {
    const int w = std::max(1, GetRenderWidth());
    const int h = std::max(1, GetRenderHeight());
    if (w == w_ && h == h_) return;
    unloadRt(scene_);
    unloadRt(a_);
    unloadRt(b_);
    scene_ = LoadRenderTexture(w, h);
    a_ = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    b_ = LoadRenderTexture(std::max(1, w / 2), std::max(1, h / 2));
    for (RenderTexture2D* rt : {&scene_, &a_, &b_}) SetTextureFilter(rt->texture, TEXTURE_FILTER_BILINEAR);
    w_ = w;
    h_ = h;
}

void ScreenBlur::beginCapture() {
    load();
    ensureSize();
    BeginTextureMode(scene_);
}

void ScreenBlur::blurPass(const RenderTexture2D& src, RenderTexture2D& dst, float raio) const {
    const float texel[2] = {1.0f / static_cast<float>(src.texture.width), 1.0f / static_cast<float>(src.texture.height)};
    BeginTextureMode(dst);
    ClearBackground(BLACK);
    BeginShaderMode(shader_);
    SetShaderValue(shader_, texelLoc_, texel, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader_, raioLoc_, &raio, SHADER_UNIFORM_FLOAT);
    const Rectangle srcR{0, 0, static_cast<float>(src.texture.width), -static_cast<float>(src.texture.height)};
    const Rectangle dstR{0, 0, static_cast<float>(dst.texture.width), static_cast<float>(dst.texture.height)};
    DrawTexturePro(src.texture, srcR, dstR, Vector2{0, 0}, 0.0f, WHITE);
    EndShaderMode();
    EndTextureMode();
}

void ScreenBlur::endCapture() {
    EndTextureMode();
    blurPass(scene_, a_, 1.4f);
    blurPass(a_, b_, 2.2f);
    captured_ = true;
}

void ScreenBlur::draw(float escurecer, float alpha) const {
    if (!captured_) return;
    const Rectangle src{0, 0, static_cast<float>(b_.texture.width), -static_cast<float>(b_.texture.height)};
    const Rectangle dst{0, 0, static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())};
    const auto v = static_cast<unsigned char>(255.0f * (1.0f - escurecer));
    DrawTexturePro(b_.texture, src, dst, Vector2{0, 0}, 0.0f,
                   Color{v, v, static_cast<unsigned char>(std::min(255, v + 18)),
                         static_cast<unsigned char>(255.0f * alpha)});
}

} // namespace warlock::fe::ui
