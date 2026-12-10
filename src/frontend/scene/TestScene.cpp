#include "scene/TestScene.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

// Igual ao MAX_MATERIAL_MAPS interno da raylib (config.h).
constexpr int kMaxMaterialMaps = 12;

// Iluminação simples: sol direcional, ambiente em hemisfério, borda neon e névoa.
const char* kLitVs = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 matView;
out vec3 fragPos;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragColor;
out vec3 camPos;
void main() {
    fragPos = vec3(matModel * vec4(vertexPosition, 1.0));
    fragTexCoord = vertexTexCoord;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    camPos = -(transpose(mat3(matView)) * matView[3].xyz);
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

const char* kLitFs = R"(#version 330
in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;
in vec3 camPos;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
out vec4 finalColor;
const vec3 lightDir = normalize(vec3(-0.45, -0.8, 0.35));
const vec3 fogColor = vec3(0.07, 0.063, 0.15);
void main() {
    // COLOR_0 dos .glb do Quaternius é máscara de pintura, não cor: ignorado.
    vec4 tex = texture(texture0, fragTexCoord) * colDiffuse;
    if (tex.a < 0.1) discard;
    vec3 n = normalize(fragNormal);
    float diff = max(dot(n, -lightDir), 0.0);
    float hemi = 0.5 + 0.5 * n.y;
    vec3 amb = mix(vec3(0.20, 0.16, 0.30), vec3(0.50, 0.52, 0.68), hemi);
    vec3 col = tex.rgb * (amb + vec3(1.0, 0.90, 0.80) * diff * 0.9);
    vec3 v = normalize(camPos - fragPos);
    float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
    col += vec3(0.85, 0.25, 0.95) * rim * 0.22;
    float d = length(camPos - fragPos);
    float fog = 1.0 - exp(-pow(d * 0.012, 2.0));
    finalColor = vec4(mix(col, fogColor, clamp(fog, 0.0, 1.0)), tex.a);
}
)";

void unloadModelWithTextures(Model& m) {
    for (int i = 0; i < m.materialCount; ++i) {
        for (int k = 0; k < kMaxMaterialMaps; ++k) {
            const unsigned id = m.materials[i].maps[k].texture.id;
            if (id == 0 || id == rlGetTextureIdDefault()) continue;
            for (int j = k + 1; j < kMaxMaterialMaps; ++j) {
                if (m.materials[i].maps[j].texture.id == id) m.materials[i].maps[j].texture.id = 0;
            }
            UnloadTexture(m.materials[i].maps[k].texture);
        }
        m.materials[i].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
    }
    UnloadModel(m);
}

} // namespace

TestScene::~TestScene() { unload(); }

int TestScene::loadModel(const std::string& path) {
    Model m = FileExists(path.c_str()) ? LoadModel(path.c_str()) : Model{};
    if (m.meshCount == 0) {
        // Sem o arquivo: um bloco simples para não quebrar o teste.
        m = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    }
    for (int i = 0; i < m.materialCount; ++i) m.materials[i].shader = shader_;
    models_.push_back(m);
    return static_cast<int>(models_.size()) - 1;
}

void TestScene::place(World& world, int model, Vector3 pos, float rotY, float scale, bool collide) {
    const BoundingBox b = GetModelBoundingBox(models_[static_cast<size_t>(model)]);
    pos.y -= b.min.y * scale;  // apoia no chão
    pieces_.push_back(Piece{model, pos, rotY, scale});
    if (!collide) return;

    // AABB pela bounding box escalada e girada (múltiplos de 90 graus).
    const Matrix t = MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale, scale),
                                                   MatrixRotateY(rotY * DEG2RAD)),
                                    MatrixTranslate(pos.x, pos.y, pos.z));
    Vector3 mn{1e9f, 1e9f, 1e9f};
    Vector3 mx{-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < 8; ++i) {
        const Vector3 c{(i & 1) ? b.max.x : b.min.x, (i & 2) ? b.max.y : b.min.y,
                        (i & 4) ? b.max.z : b.min.z};
        const Vector3 p = Vector3Transform(c, t);
        mn = Vector3Min(mn, p);
        mx = Vector3Max(mx, p);
    }
    world.addCollider(AABB{{mn.x, mn.y, mn.z}, {mx.x, mx.y, mx.z}});
}

void TestScene::build(const std::string& assetsDir, World& world) {
    unload();
    shader_ = LoadShaderFromMemory(kLitVs, kLitFs);

    // Chão de asfalto repetido.
    Mesh plane = GenMeshPlane(160.0f, 160.0f, 1, 1);
    for (int i = 0; i < plane.vertexCount * 2; ++i) plane.texcoords[i] *= 40.0f;
    UpdateMeshBuffer(plane, 1, plane.texcoords, plane.vertexCount * 2 * static_cast<int>(sizeof(float)), 0);
    ground_ = LoadModelFromMesh(plane);
    const std::string tex = assetsDir + "/textures/asphalt_02_albedo.jpg";
    if (FileExists(tex.c_str())) {
        groundTex_ = LoadTexture(tex.c_str());
        GenTextureMipmaps(&groundTex_);
        SetTextureFilter(groundTex_, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(groundTex_, TEXTURE_WRAP_REPEAT);
        ground_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = groundTex_;
    }
    ground_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = Color{150, 150, 165, 255};
    ground_.materials[0].shader = shader_;

    const std::string city = assetsDir + "/models/city/";
    const int large = loadModel(city + "bld_downtown_large.glb");
    const int medium = loadModel(city + "bld_downtown_medium.glb");
    const int small = loadModel(city + "bld_downtown_small.glb");
    const int skyA = loadModel(city + "bld_skyscraper_a.glb");
    const int skyB = loadModel(city + "bld_skyscraper_b.glb");
    const int skyC = loadModel(city + "bld_skyscraper_c.glb");
    const int comK = loadModel(city + "bld_commercial_k.glb");
    const int indA = loadModel(city + "bld_industrial_a.glb");
    const int taxi = loadModel(city + "car_taxi.glb");
    const int fut = loadModel(city + "car_future.glb");
    const int cont = loadModel(city + "prop_container_a.glb");
    const int luz = loadModel(city + "prop_streetlight_curved.glb");

    place(world, large, {-26, 0, 42}, 0, 1.0f);
    place(world, medium, {20, 0, 40}, 0, 1.0f);
    place(world, small, {0, 0, 62}, 0, 1.0f);
    place(world, skyB, {-20, 0, 10}, 0, 7.0f);
    place(world, skyC, {22, 0, 8}, 0, 7.0f);
    place(world, skyA, {2, 0, -24}, 0, 7.0f);
    place(world, comK, {-18, 0, -16}, 90, 6.0f);
    place(world, indA, {20, 0, -18}, 0, 6.0f);
    place(world, taxi, {7, 0, 14}, 90, 1.6f);
    place(world, fut, {-8, 0, 20}, 0, 1.7f);
    place(world, cont, {9, 0, -6}, 0, 2.0f);
    for (int i = 0; i < 4; ++i) {
        place(world, luz, {-5.0f, 0, -8.0f + 12.0f * static_cast<float>(i)}, 270, 8.0f, false);
    }

    world.setBounds(AABB{{-70, -10, -70}, {70, 100, 70}});
    built_ = true;
}

void TestScene::unload() {
    if (!built_) return;
    for (Model& m : models_) unloadModelWithTextures(m);
    models_.clear();
    pieces_.clear();
    ground_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
    ground_.materials[0].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
    UnloadModel(ground_);
    if (groundTex_.id > 0) UnloadTexture(groundTex_);
    groundTex_ = Texture2D{};
    UnloadShader(shader_);
    shader_ = Shader{};
    built_ = false;
}

void TestScene::draw() const {
    if (!built_) return;
    DrawModel(ground_, Vector3{0, 0, 0}, 1.0f, WHITE);
    for (const Piece& p : pieces_) {
        DrawModelEx(models_[static_cast<size_t>(p.model)], p.pos, Vector3{0, 1, 0}, p.rotY,
                    Vector3{p.scale, p.scale, p.scale}, WHITE);
    }
}

} // namespace warlock::fe
