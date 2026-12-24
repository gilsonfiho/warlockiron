#include "ui/ItemIcons.hpp"

#include <algorithm>
#include <cmath>

#include "character/OutfitTint.hpp"
#include "raymath.h"

namespace warlock::fe::ui {

namespace {
constexpr int kTam = 192;
} // namespace

const char* const kStudioVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec2 fragTexCoord;
out vec4 fragColor;
out vec3 fragNormal;
void main() {
    fragTexCoord = vertexTexCoord;
    fragColor = vertexColor;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

namespace {
// Luz de preenchimento + luz principal + contorno frio, para a peça "descolar" do fundo do slot.
const char* kFs = R"(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec4 emissive;
out vec4 finalColor;
void main() {
    vec4 tex = texture(texture0, fragTexCoord);
    vec3 vc = fragColor.a < 0.5 ? vec3(1.0) : fragColor.rgb;
    vec3 base = tex.rgb * colDiffuse.rgb * vc;
    vec3 n = normalize(fragNormal);
    float key = max(dot(n, normalize(vec3(-0.45, 0.75, 0.55))), 0.0);
    float fill = max(dot(n, normalize(vec3(0.7, -0.1, 0.5))), 0.0);
    float rim = pow(1.0 - max(n.z, 0.0), 2.5);
    vec3 col = base * (0.34 + 0.85 * key + 0.25 * fill) + vec3(0.30, 0.65, 1.0) * rim * 0.35 + emissive.rgb;
    finalColor = vec4(col, 1.0);
}
)";

std::string join(const std::string& a, const std::string& b) { return a + "/" + b; }

// Cor da peça na miniatura: a tintura aplicada vence a tinta de fábrica da variante.
const std::array<uint8_t, 3>* tintaDe(const ItemDef& d, const std::array<uint8_t, 3>* tintura) {
    if (d.tipo != ItemType::Armadura) return nullptr;
    return tintura ? tintura : d.temTintaBase ? &d.tintaBase : nullptr;
}

// Caixa só dos vértices de um lado do corpo (x > 0) e, com `frente`, também da metade da frente (z > 0).
BoundingBox sideBox(const Model& m, bool frente) {
    BoundingBox b{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
    for (int i = 0; i < m.meshCount; ++i) {
        const Mesh& mesh = m.meshes[i];
        for (int v = 0; mesh.vertices && v < mesh.vertexCount; ++v) {
            const Vector3 p{mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2]};
            if (p.x <= 0.0f || (frente && p.z <= 0.0f)) continue;
            b.min = Vector3Min(b.min, p);
            b.max = Vector3Max(b.max, p);
        }
    }
    return b.max.x > b.min.x ? b : GetModelBoundingBox(m);
}

std::string chave(const std::string& path, const std::array<uint8_t, 3>* tinta) {
    if (!tinta) return path;
    return path + "|" + std::to_string((*tinta)[0]) + "," + std::to_string((*tinta)[1]) + "," + std::to_string((*tinta)[2]);
}
} // namespace

void ItemIcons::ensureShader() {
    if (shaderOk_) return;
    shader_ = LoadShaderFromMemory(kStudioVertexShader, kFs);
    shaderOk_ = shader_.id > 0;
    if (shaderOk_) emissiveLoc_ = GetShaderLocation(shader_, "emissive");
}

void ItemIcons::unload() {
    for (auto& [k, e] : cache_) {
        if (e.ok) UnloadRenderTexture(e.rt);
    }
    cache_.clear();
    if (shaderOk_) UnloadShader(shader_);
    shaderOk_ = false;
}

std::string ItemIcons::modelPath(const ItemDef& d, const std::string& racaId) const {
    if (!d.visual.modelo.empty()) return join(assets_, d.visual.modelo);
    const bool noCorpo = std::find(kBodySlots.begin(), kBodySlots.end(), d.slot) != kBodySlots.end();
    if (d.tipo != ItemType::Armadura || !noCorpo) return {};
    for (const std::string& raca : {racaId, std::string("humano")}) {
        const std::string p = join(assets_, "models/outfits/" + (d.modelo.empty() ? d.id : d.modelo) + "/" + raca + ".glb");
        if (FileExists(p.c_str())) return p;
    }
    return {};
}

const Texture2D* ItemIcons::get(const ItemDef& d, const std::string& racaId, const std::array<uint8_t, 3>* tintura) const {
    const std::string path = modelPath(d, racaId);
    if (path.empty()) return nullptr;
    auto it = cache_.find(chave(path, tintaDe(d, tintura)));
    return it != cache_.end() && it->second.ok ? &it->second.rt.texture : nullptr;
}

bool ItemIcons::prepare(const ItemDef& d, const std::string& racaId, const std::array<uint8_t, 3>* tintura) {
    const std::string path = modelPath(d, racaId);
    if (path.empty()) return false;
    const std::array<uint8_t, 3>* tinta = tintaDe(d, tintura);
    const std::string id = chave(path, tinta);
    auto it = cache_.find(id);
    if (it != cache_.end()) return it->second.ok;
    if (orcamento_ <= 0) return false;
    --orcamento_;
    // Luvas ficam longe uma da outra (braços abertos) e as patas do robô nos quatro cantos: mostra uma só, de perto.
    const Recorte recorte = d.slot == EquipSlot::Maos                      ? Recorte::Lado
                            : d.slot == EquipSlot::Pes && racaId == "robo" ? Recorte::Canto
                                                                           : Recorte::Inteiro;
    Entry e;
    render(path, !d.visual.modelo.empty(), tinta, recorte, e);
    const bool ok = e.ok;
    cache_[id] = e;  // guarda também a falha: não tenta de novo a cada quadro
    return ok;
}

bool ItemIcons::render(const std::string& path, bool arma, const std::array<uint8_t, 3>* tinta, Recorte recorte, Entry& out) {
    if (!FileExists(path.c_str())) return false;
    ensureShader();
    Model model = LoadModel(path.c_str());
    if (model.meshCount <= 0) {
        UnloadModel(model);
        return false;
    }
    if (tinta) tintOutfit(model, *tinta);  // [roupas] a mesma cor que a peça tem no corpo
    const BoundingBox caixa = recorte == Recorte::Inteiro ? GetModelBoundingBox(model) : sideBox(model, recorte == Recorte::Canto);
    const Vector3 c = Vector3Scale(Vector3Add(caixa.min, caixa.max), 0.5f);
    const Vector3 tam = Vector3Subtract(caixa.max, caixa.min);

    // Arma: eixo mais comprido na diagonal (lâmina para cima à direita) com uma volta em torno dele
    // para mostrar volume. Roupa: de frente, girada um pouco.
    Matrix m = MatrixTranslate(-c.x, -c.y, -c.z);
    if (arma) {
        Matrix giro;
        if (tam.x >= tam.y && tam.x >= tam.z) giro = MatrixMultiply(MatrixRotateX(0.55f), MatrixRotateZ(PI * 0.25f));
        else if (tam.z > tam.y) giro = MatrixMultiply(MatrixMultiply(MatrixRotateX(-PI * 0.5f), MatrixRotateY(0.55f)), MatrixRotateZ(-PI * 0.25f));
        else giro = MatrixMultiply(MatrixRotateY(0.55f), MatrixRotateZ(-PI * 0.25f));
        m = MatrixMultiply(m, giro);
    } else {
        m = MatrixMultiply(m, MatrixRotateY(-0.45f));
    }
    m = MatrixMultiply(model.transform, m);

    const float raio = std::max(0.01f, Vector3Length(tam) * 0.5f);
    const float fov = 28.0f;
    const float dist = raio / std::sin(fov * 0.5f * DEG2RAD) * (arma ? 0.86f : 0.8f);
    Camera3D cam{};
    cam.position = Vector3{0.0f, 0.0f, dist};
    cam.target = Vector3{0.0f, 0.0f, 0.0f};
    cam.up = Vector3{0.0f, 1.0f, 0.0f};
    cam.fovy = fov;
    cam.projection = CAMERA_PERSPECTIVE;

    out.rt = LoadRenderTexture(kTam, kTam);
    if (out.rt.id == 0) {
        UnloadModel(model);
        return false;
    }
    SetTextureFilter(out.rt.texture, TEXTURE_FILTER_BILINEAR);
    BeginTextureMode(out.rt);
    ClearBackground(BLANK);
    BeginMode3D(cam);
    for (int i = 0; i < model.meshCount; ++i) {
        const int mi = model.meshMaterial ? model.meshMaterial[i] : 0;
        Material mat = model.materials[mi];
        mat.maps[MATERIAL_MAP_DIFFUSE].color.a = 255;
        if (shaderOk_) {
            mat.shader = shader_;
            const Color em = mat.maps[MATERIAL_MAP_EMISSION].color;
            const float e[4] = {em.r / 255.0f, em.g / 255.0f, em.b / 255.0f, 1.0f};
            if (emissiveLoc_ >= 0) SetShaderValue(shader_, emissiveLoc_, e, SHADER_UNIFORM_VEC4);
        }
        DrawMesh(model.meshes[i], mat, m);
    }
    EndMode3D();
    EndTextureMode();
    UnloadModel(model);
    out.ok = true;
    return true;
}

} // namespace warlock::fe::ui
