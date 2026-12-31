#include "city/CityRenderer.hpp"

#include <algorithm>
#include <cmath>

#include "Assets.hpp"
#include "raymath.h"
#include "rlgl.h"

namespace warlock::fe {
namespace {

// Malha montada na CPU (triângulos sem índice) e enviada para a GPU.
struct MeshBuilder {
    std::vector<float> v;
    std::vector<float> t;
    std::vector<float> n;
    std::vector<unsigned char> c;

    void vert(Vector3 p, Vector2 uv, Vector3 nn, Color col) {
        v.insert(v.end(), {p.x, p.y, p.z});
        t.insert(t.end(), {uv.x, uv.y});
        n.insert(n.end(), {nn.x, nn.y, nn.z});
        c.insert(c.end(), {col.r, col.g, col.b, col.a});
    }

    // Quad a-b-c-d; a ordem é corrigida para a face olhar para "normal".
    void quad(Vector3 a, Vector3 b, Vector3 cc, Vector3 d, Vector2 ua, Vector2 ub, Vector2 uc,
              Vector2 ud, Vector3 normal, Color col = WHITE) {
        const Vector3 face = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(cc, a));
        if (Vector3DotProduct(face, normal) < 0.0f) {
            std::swap(b, d);
            std::swap(ub, ud);
        }
        vert(a, ua, normal, col);
        vert(b, ub, normal, col);
        vert(cc, uc, normal, col);
        vert(a, ua, normal, col);
        vert(cc, uc, normal, col);
        vert(d, ud, normal, col);
    }

    // Retângulo horizontal na altura y com UV em metros / escala.
    void flat(float x0, float z0, float x1, float z1, float y, float escalaUv, Color col = WHITE) {
        const float k = 1.0f / escalaUv;
        quad({x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0 * k, z0 * k}, {x0 * k, z1 * k},
             {x1 * k, z1 * k}, {x1 * k, z0 * k}, {0, 1, 0}, col);
    }

    bool empty() const { return v.empty(); }

    Mesh build() const {
        Mesh m{};
        m.vertexCount = static_cast<int>(v.size() / 3);
        m.triangleCount = m.vertexCount / 3;
        m.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(v.size() * sizeof(float))));
        m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(t.size() * sizeof(float))));
        m.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(n.size() * sizeof(float))));
        m.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(c.size())));
        std::copy(v.begin(), v.end(), m.vertices);
        std::copy(t.begin(), t.end(), m.texcoords);
        std::copy(n.begin(), n.end(), m.normals);
        std::copy(c.begin(), c.end(), m.colors);
        UploadMesh(&m, false);
        return m;
    }
};

// Ajustes visuais por textura de chão: metros por repetição e quão molhada.
struct GroundStyle {
    const char* nome;
    float escalaUv;
    float molhado;
};
const GroundStyle kGroundStyles[] = {
    {"asphalt_02", 6.0f, 1.0f},
    {"square_concrete_pavers", 2.5f, 0.55f},
    {"concrete_panels", 4.0f, 0.5f},
    {"leafy_grass", 3.0f, 0.1f},
    {"mossy_cobblestone", 2.5f, 0.45f},
    {"metal_plate", 3.0f, 0.6f},
    {"corrugated_iron_02", 3.0f, 0.4f},
    {"painted_metal_shutter", 3.0f, 0.4f},
};

GroundStyle styleFor(const std::string& nome) {
    for (const auto& s : kGroundStyles) {
        if (nome == s.nome) return s;
    }
    return {"", 3.0f, 0.5f};
}

Color toColor(const Rgb& c, unsigned char a = 255) { return Color{c.r, c.g, c.b, a}; }

Color scaleColor(Color c, float k, unsigned char a) {
    auto f = [k](unsigned char v) {
        return static_cast<unsigned char>(std::min(255.0f, static_cast<float>(v) * k));
    };
    return Color{f(c.r), f(c.g), f(c.b), a};
}

void unloadModelTextures(Model& m) {
    for (int i = 0; i < m.materialCount; ++i) {
        for (int j = 0; j < 12; ++j) {  // 12 = MAX_MATERIAL_MAPS da raylib
            Texture2D& t = m.materials[i].maps[j].texture;
            if (t.id > 0 && t.id != rlGetTextureIdDefault()) {
                rlUnloadTexture(t.id);
                t.id = 0;
            }
        }
        m.materials[i].shader = Shader{rlGetShaderIdDefault(), rlGetShaderLocsDefault()};
    }
}

void quadTex(const Vector3 c[4], Color col, float v0, float v1) {
    // c: TL, BL, BR, TR (anti-horário visto de frente)
    rlColor4ub(col.r, col.g, col.b, col.a);
    rlTexCoord2f(0.0f, v0);
    rlVertex3f(c[0].x, c[0].y, c[0].z);
    rlTexCoord2f(0.0f, v1);
    rlVertex3f(c[1].x, c[1].y, c[1].z);
    rlTexCoord2f(1.0f, v1);
    rlVertex3f(c[2].x, c[2].y, c[2].z);
    rlTexCoord2f(1.0f, v0);
    rlVertex3f(c[3].x, c[3].y, c[3].z);
}

} // namespace

CityRenderer::~CityRenderer() { unload(); }

void CityRenderer::unload() {
    if (!loaded_) return;
    for (auto& [id, e] : models_) {
        unloadModelTextures(e.model);
        UnloadModel(e.model);
    }
    models_.clear();
    if (cubo_.vertexCount > 0) {  // o shader do material é do Environment: não descarregar
        UnloadMesh(cubo_);
        MemFree(matCubo_.maps);
        cubo_ = Mesh{};
    }
    for (auto& [nome, t] : textures_) UnloadTexture(t);
    textures_.clear();
    for (auto& [k, s] : signTextures_) UnloadRenderTexture(s.rt);
    signTextures_.clear();
    lamps_.clear();
    for (GroundLayer& g : ground_) {
        if (!g.ok) continue;
        UnloadMesh(g.mesh);
        MemFree(g.material.maps);
    }
    ground_.clear();
    instances_.clear();
    signs_.clear();
    colliders_.clear();
    if (ownsFont_) unloadUiFont(signFont_);
    ownsFont_ = false;
    UnloadTexture(haloTex_);
    UnloadTexture(beamTex_);
    loaded_ = false;
}

Texture2D CityRenderer::getTexture(const std::string& nome) {
    const auto it = textures_.find(nome);
    if (it != textures_.end()) return it->second;
    Texture2D t{};
    const std::string path = assetsDir_ + "/textures/" + nome + "_albedo.jpg";
    if (FileExists(path.c_str())) t = LoadTexture(path.c_str());
    if (t.id == 0) {
        Image img = GenImageChecked(64, 64, 8, 8, Color{60, 60, 70, 255}, Color{40, 40, 50, 255});
        t = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    textures_[nome] = t;
    return t;
}

Model* CityRenderer::getModel(const std::string& id, const CityDefs& defs, Environment& env) {
    const auto it = models_.find(id);
    if (it != models_.end()) return &it->second.model;
    const ModelDef* def = defs.findModel(id);
    if (!def) return nullptr;

    ModelEntry e;
    const std::string path = assetsDir_ + "/models/" + def->arquivo;
    if (FileExists(path.c_str())) e.model = LoadModel(path.c_str());
    if (e.model.meshCount == 0) {
        // Fallback: caixa do tamanho do modelo, só para não sumir da cena.
        const Vector3 tam{def->max.x - def->min.x, def->max.y - def->min.y, def->max.z - def->min.z};
        e.model = LoadModelFromMesh(GenMeshCube(tam.x, tam.y, tam.z));
        e.model.transform = MatrixTranslate((def->min.x + def->max.x) * 0.5f,
                                            (def->min.y + def->max.y) * 0.5f,
                                            (def->min.z + def->max.z) * 0.5f);
        e.fallback = true;
    }
    for (int i = 0; i < e.model.materialCount; ++i) {
        Texture2D& t = e.model.materials[i].maps[MATERIAL_MAP_ALBEDO].texture;
        if (t.id > 0 && t.id != rlGetTextureIdDefault() && t.mipmaps <= 1) {
            GenTextureMipmaps(&t);
            SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
        }
    }
    // Folhagem precisa do recorte de alfa; o resto usa a variante opaca.
    const bool folhagem = def->categoria == "arvore" || def->categoria == "planta";
    for (int i = 0; i < e.model.materialCount; ++i) {
        e.model.materials[i].shader = folhagem ? env.litShader() : env.opaqueShader();
    }
    auto [pos, ok] = models_.emplace(id, e);
    (void)ok;
    return &pos->second.model;
}

void CityRenderer::load(const std::string& assetsDir, const CityLayout& city, const CityDefs& defs,
                        Environment& env) {
    unload();
    assetsDir_ = assetsDir;
    loaded_ = true;
    defs_ = &defs;  // [veiculos]
    molhado_ = defs.mundo.ambiente.molhado;
    lights_ = &city.luzes;

    // Texturas de brilho (halo radial e cone de luz na chuva).
    Image halo = GenImageGradientRadial(128, 128, 0.0f, WHITE, BLANK);
    haloTex_ = LoadTextureFromImage(halo);
    UnloadImage(halo);
    Image beam = GenImageColor(32, 128, BLANK);
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 32; ++x) {
            const float fy = 1.0f - static_cast<float>(y) / 127.0f;
            const float fx = std::sin(PI * (static_cast<float>(x) + 0.5f) / 32.0f);
            const float a = std::pow(fy, 1.4f) * fx * fx;
            ImageDrawPixel(&beam, x, y, Color{255, 255, 255, static_cast<unsigned char>(a * 255.0f)});
        }
    }
    beamTex_ = LoadTextureFromImage(beam);
    UnloadImage(beam);
    SetTextureFilter(haloTex_, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(beamTex_, TEXTURE_FILTER_BILINEAR);

    buildGround(city, env);

    for (const Placement& p : city.instancias) {
        Model* m = getModel(p.modelo, defs, env);
        if (!m) continue;
        Instance inst;
        inst.model = m;
        const Matrix t = MatrixMultiply(MatrixMultiply(MatrixScale(p.escala.x, p.escala.y, p.escala.z),
                                                       MatrixRotateY(p.yaw)),
                                        MatrixTranslate(p.pos.x, p.pos.y, p.pos.z));
        inst.transform = MatrixMultiply(m->transform, t);
        const Vec3 c = p.caixa.center();
        inst.centro = {c.x, c.y, c.z};
        inst.raio = length(p.caixa.size()) * 0.5f;
        inst.tinta = toColor(p.tinta);
        inst.emissivo = p.emissivo;
        switch (p.tipo) {
        case PlacementKind::Predio: inst.distMax = 600.0f; inst.emissivo += 0.04f; break;
        case PlacementKind::Horizonte: inst.distMax = 5000.0f; inst.emissivo += 0.03f; break;
        case PlacementKind::Carro: inst.distMax = 130.0f; break;
        case PlacementKind::Poste: inst.distMax = 160.0f; break;
        case PlacementKind::Vegetacao: inst.distMax = inst.raio > 2.5f ? 140.0f : 60.0f; break;
        case PlacementKind::Prop: inst.distMax = inst.raio > 3.0f ? 180.0f : 90.0f; break;
        }
        instances_.push_back(inst);
        if (p.colide) colliders_.push_back(p.colisao);
    }
    // Agrupa por modelo (menos troca de textura).
    std::stable_sort(instances_.begin(), instances_.end(),
                     [](const Instance& a, const Instance& b) { return a.model < b.model; });

    signFont_ = loadUiFont(assetsDir + "/fonts/title.ttf", 72);
    ownsFont_ = signFont_.texture.id != GetFontDefault().texture.id;
    buildSigns(city.letreiros);
    signsCidade_ = signs_.size();

    stats_.instancias = static_cast<int>(instances_.size());
    stats_.letreiros = static_cast<int>(signs_.size());
    stats_.modelos = static_cast<int>(models_.size());
    TraceLog(LOG_INFO, "CIDADE: %d instâncias, %d modelos, %d letreiros, %d luzes",
             stats_.instancias, stats_.modelos, stats_.letreiros, static_cast<int>(city.luzes.size()));
}

void CityRenderer::buildGround(const CityLayout& city, Environment& env) {
    const float h = city.config.alturaCalcada;
    std::map<std::string, MeshBuilder> camadas;

    // Asfalto (ou o chão do mundo, ex.: relva em Eldoria): um plano grande que some na névoa.
    {
        const AABB& L = city.limites;
        const float m = 260.0f;
        const std::string& base = city.config.ambiente.texturaChao;
        camadas[base].flat(L.min.x - m, L.min.z - m, L.max.x + m, L.max.z + m, 0.0f, styleFor(base).escalaUv);
    }

    for (const Block& b : city.quarteiroes) {
        const District& d = city.distritos[static_cast<size_t>(b.distrito)];
        const RectXZ& C = b.calcada;
        const RectXZ& I = b.interior;
        MeshBuilder& calc = camadas[d.texCalcada];
        const float uc = styleFor(d.texCalcada).escalaUv;
        calc.flat(C.x0, I.z1, C.x1, C.z1, h, uc);
        calc.flat(C.x0, C.z0, C.x1, I.z0, h, uc);
        calc.flat(C.x0, I.z0, I.x0, I.z1, h, uc);
        calc.flat(I.x1, I.z0, C.x1, I.z1, h, uc);
        camadas[d.texQuarteirao].flat(I.x0, I.z0, I.x1, I.z1, h, styleFor(d.texQuarteirao).escalaUv);

        // Meio-fio: faces verticais da calçada (mundo aberto não tem).
        if (!city.config.meioFio) continue;
        const float k = 1.0f / uc;
        const float v1 = h * k;
        calc.quad({C.x0, 0, C.z1}, {C.x0, h, C.z1}, {C.x1, h, C.z1}, {C.x1, 0, C.z1}, {C.x0 * k, 0},
                  {C.x0 * k, v1}, {C.x1 * k, v1}, {C.x1 * k, 0}, {0, 0, 1});
        calc.quad({C.x0, 0, C.z0}, {C.x0, h, C.z0}, {C.x1, h, C.z0}, {C.x1, 0, C.z0}, {C.x0 * k, 0},
                  {C.x0 * k, v1}, {C.x1 * k, v1}, {C.x1 * k, 0}, {0, 0, -1});
        calc.quad({C.x1, 0, C.z0}, {C.x1, h, C.z0}, {C.x1, h, C.z1}, {C.x1, 0, C.z1}, {C.z0 * k, 0},
                  {C.z0 * k, v1}, {C.z1 * k, v1}, {C.z1 * k, 0}, {1, 0, 0});
        calc.quad({C.x0, 0, C.z0}, {C.x0, h, C.z0}, {C.x0, h, C.z1}, {C.x0, 0, C.z1}, {C.z0 * k, 0},
                  {C.z0 * k, v1}, {C.z1 * k, v1}, {C.z1 * k, 0}, {-1, 0, 0});
    }

    // [eldoria] Terraços: topo na altura do piso físico e paredes de pedra até o chão.
    for (const Platform& t : city.plataformas) {
        const RectXZ& A = t.area;
        MeshBuilder& mb = camadas[t.textura];
        const float u = styleFor(t.textura).escalaUv;
        const float k = 1.0f / u;
        const float v1 = t.altura * k;
        mb.flat(A.x0, A.z0, A.x1, A.z1, t.altura, u);
        mb.quad({A.x0, 0, A.z1}, {A.x0, t.altura, A.z1}, {A.x1, t.altura, A.z1}, {A.x1, 0, A.z1}, {A.x0 * k, 0},
                {A.x0 * k, v1}, {A.x1 * k, v1}, {A.x1 * k, 0}, {0, 0, 1});
        mb.quad({A.x0, 0, A.z0}, {A.x0, t.altura, A.z0}, {A.x1, t.altura, A.z0}, {A.x1, 0, A.z0}, {A.x0 * k, 0},
                {A.x0 * k, v1}, {A.x1 * k, v1}, {A.x1 * k, 0}, {0, 0, -1});
        mb.quad({A.x1, 0, A.z0}, {A.x1, t.altura, A.z0}, {A.x1, t.altura, A.z1}, {A.x1, 0, A.z1}, {A.z0 * k, 0},
                {A.z0 * k, v1}, {A.z1 * k, v1}, {A.z1 * k, 0}, {1, 0, 0});
        mb.quad({A.x0, 0, A.z0}, {A.x0, t.altura, A.z0}, {A.x0, t.altura, A.z1}, {A.x0, 0, A.z1}, {A.z0 * k, 0},
                {A.z0 * k, v1}, {A.z1 * k, v1}, {A.z1 * k, 0}, {-1, 0, 0});
    }

    // Faixas: tracejado central, bordas do estacionamento e faixas de pedestre.
    MeshBuilder faixas;
    const float y = 0.02f;
    const Color amarelo{235, 190, 70, 255};
    const Color branco{210, 210, 215, 255};
    for (const Street& s : city.ruas) {
        const District* d = city.districtAt(s.area.center());
        const bool zebra = d && d->faixasPedestre;
        if (s.aoLongoDeX) {
            const float zc = (s.area.z0 + s.area.z1) * 0.5f;
            for (float x = s.area.x0 + 2.0f; x + 3.0f < s.area.x1 - 2.0f; x += 6.0f) {
                faixas.flat(x, zc - 0.08f, x + 3.0f, zc + 0.08f, y, 1.0f, amarelo);
            }
            faixas.flat(s.area.x0, s.rolamento.z0 - 0.06f, s.area.x1, s.rolamento.z0 + 0.06f, y, 1.0f, branco);
            faixas.flat(s.area.x0, s.rolamento.z1 - 0.06f, s.area.x1, s.rolamento.z1 + 0.06f, y, 1.0f, branco);
            if (zebra) {
                for (float z = s.area.z0 + 0.6f; z + 0.5f < s.area.z1 - 0.4f; z += 1.1f) {
                    faixas.flat(s.area.x0 + 0.5f, z, s.area.x0 + 3.5f, z + 0.55f, y, 1.0f, branco);
                    faixas.flat(s.area.x1 - 3.5f, z, s.area.x1 - 0.5f, z + 0.55f, y, 1.0f, branco);
                }
            }
        } else {
            const float xc = (s.area.x0 + s.area.x1) * 0.5f;
            for (float z = s.area.z0 + 2.0f; z + 3.0f < s.area.z1 - 2.0f; z += 6.0f) {
                faixas.flat(xc - 0.08f, z, xc + 0.08f, z + 3.0f, y, 1.0f, amarelo);
            }
            faixas.flat(s.rolamento.x0 - 0.06f, s.area.z0, s.rolamento.x0 + 0.06f, s.area.z1, y, 1.0f, branco);
            faixas.flat(s.rolamento.x1 - 0.06f, s.area.z0, s.rolamento.x1 + 0.06f, s.area.z1, y, 1.0f, branco);
            if (zebra) {
                for (float x = s.area.x0 + 0.6f; x + 0.5f < s.area.x1 - 0.4f; x += 1.1f) {
                    faixas.flat(x, s.area.z0 + 0.5f, x + 0.55f, s.area.z0 + 3.5f, y, 1.0f, branco);
                    faixas.flat(x, s.area.z1 - 3.5f, x + 0.55f, s.area.z1 - 0.5f, y, 1.0f, branco);
                }
            }
        }
    }

    auto addLayer = [&](const MeshBuilder& mb, Texture2D tex, float wet) {
        if (mb.empty()) return;
        GroundLayer g;
        g.mesh = mb.build();
        g.material = LoadMaterialDefault();
        g.material.shader = env.opaqueShader();
        g.material.maps[MATERIAL_MAP_ALBEDO].texture = tex;
        g.wet = wet;
        g.ok = true;
        ground_.push_back(g);
    };
    for (auto& [nome, mb] : camadas) addLayer(mb, getTexture(nome), styleFor(nome).molhado);

    Image branco1 = GenImageColor(2, 2, WHITE);
    Texture2D texBranca = LoadTextureFromImage(branco1);
    UnloadImage(branco1);
    textures_["__branco"] = texBranca;
    addLayer(faixas, texBranca, 0.8f);
}

CityRenderer::SignTexture& CityRenderer::signTexture(const std::string& texto, bool vertical) {
    const std::string chave = texto + (vertical ? "|v" : "|h");
    const auto it = signTextures_.find(chave);
    if (it != signTextures_.end()) return it->second;

    const float fs = 72.0f;
    const float esp = 3.0f;
    SignTexture st;
    std::vector<std::string> letras;
    if (vertical) {
        for (size_t i = 0; i < texto.size();) {
            int n = 0;
            GetCodepointNext(texto.c_str() + i, &n);
            if (n <= 0) n = 1;
            const std::string letra = texto.substr(i, static_cast<size_t>(n));
            if (letra != " ") letras.push_back(letra);
            i += static_cast<size_t>(n);
        }
    }
    const Vector2 ts = MeasureTextEx(signFont_, texto.c_str(), fs, esp);
    const int W = vertical ? 132 : std::min(2048, static_cast<int>(ts.x) + 110);
    const int H = vertical ? std::min(2048, static_cast<int>(letras.size()) * 80 + 70) : 150;
    st.rt = LoadRenderTexture(W, H);
    st.aspecto = static_cast<float>(W) / static_cast<float>(H);

    BeginTextureMode(st.rt);
    ClearBackground(BLANK);
    const Rectangle painel{10, 10, static_cast<float>(W - 20), static_cast<float>(H - 20)};
    DrawRectangleRounded(painel, vertical ? 0.12f : 0.3f, 8, Color{22, 14, 32, 225});
    for (int k = 3; k >= 1; --k) {
        DrawRectangleRoundedLinesEx(painel, vertical ? 0.12f : 0.3f, 8, 3.0f + 3.0f * static_cast<float>(k),
                                    Color{255, 255, 255, 26});
    }
    DrawRectangleRoundedLinesEx(painel, vertical ? 0.12f : 0.3f, 8, 3.0f, Color{255, 255, 255, 235});

    auto desenha = [&](const char* s, Vector2 p) {
        for (int k = 0; k < 12; ++k) {
            const float a = static_cast<float>(k) * PI / 6.0f;
            const Vector2 o{p.x + std::cos(a) * 6.0f, p.y + std::sin(a) * 6.0f};
            DrawTextEx(signFont_, s, o, fs, esp, Color{255, 255, 255, 30});
        }
        DrawTextEx(signFont_, s, p, fs, esp, WHITE);
    };
    if (vertical) {
        float yy = 35.0f;
        for (const std::string& l : letras) {
            const Vector2 m = MeasureTextEx(signFont_, l.c_str(), fs, esp);
            desenha(l.c_str(), {(static_cast<float>(W) - m.x) * 0.5f, yy});
            yy += 80.0f;
        }
    } else {
        desenha(texto.c_str(), {(static_cast<float>(W) - ts.x) * 0.5f, (static_cast<float>(H) - ts.y) * 0.5f});
    }
    EndTextureMode();
    GenTextureMipmaps(&st.rt.texture);
    SetTextureFilter(st.rt.texture, TEXTURE_FILTER_TRILINEAR);

    auto [pos, ok] = signTextures_.emplace(chave, st);
    (void)ok;
    return pos->second;
}

void CityRenderer::setExtraSigns(const std::vector<NeonSign>& letreiros) {
    if (!loaded_) return;
    signs_.resize(signsCidade_);
    signs_.erase(std::remove_if(signs_.begin(), signs_.end(), [&](const SignInstance& a) {
        return std::any_of(letreiros.begin(), letreiros.end(), [&](const NeonSign& n) {
            const float dx = a.centro.x - n.pos.x;
            const float dz = a.centro.z - n.pos.z;
            return std::sqrt(dx * dx + dz * dz) < (a.largura + n.largura) * 0.5f + 0.4f &&
                   std::fabs(a.centro.y - n.pos.y) < (a.altura + n.altura) * 0.5f + 0.4f;
        });
    }), signs_.end());
    signsCidade_ = signs_.size();
    buildSigns(letreiros);
}

void CityRenderer::drawSignsOnly(const Camera3D& cam, Environment& env, float tempo) {
    if (!loaded_) return;
    setView(cam);
    drawSigns(cam, env, tempo);
}

void CityRenderer::buildSigns(const std::vector<NeonSign>& letreiros) {
    for (const NeonSign& s : letreiros) {
        SignTexture& st = signTexture(s.texto, s.vertical);
        float w = s.largura;
        float h = s.altura;
        if (s.vertical) {
            h = w / st.aspecto;
            if (h > s.altura) {
                h = s.altura;
                w = h * st.aspecto;
            }
        } else {
            w = h * st.aspecto;
            if (w > s.largura) {
                w = s.largura;
                h = w / st.aspecto;
            }
        }
        const int lados = s.vertical ? 2 : 1;
        for (int lado = 0; lado < lados; ++lado) {
            const float sinal = lado == 0 ? 1.0f : -1.0f;
            const Vector3 n{s.normal.x * sinal, 0.0f, s.normal.z * sinal};
            const Vector3 r{n.z, 0.0f, -n.x};
            const Vector3 up{0, 1, 0};
            SignInstance si;
            si.textura = st.rt.texture.id;
            si.centro = Vector3Add({s.pos.x, s.pos.y, s.pos.z}, Vector3Scale(n, 0.04f));
            si.normal = n;
            si.largura = w;
            si.altura = h;
            const Vector3 hr = Vector3Scale(r, w * 0.5f);
            const Vector3 hu = Vector3Scale(up, h * 0.5f);
            si.cantos[0] = Vector3Add(Vector3Subtract(si.centro, hr), hu);
            si.cantos[1] = Vector3Subtract(Vector3Subtract(si.centro, hr), hu);
            si.cantos[2] = Vector3Subtract(Vector3Add(si.centro, hr), hu);
            si.cantos[3] = Vector3Add(Vector3Add(si.centro, hr), hu);
            si.cor = toColor(s.cor);
            si.fase = s.fase;
            si.tremor = s.tremor;
            signs_.push_back(si);
        }
    }
}

bool CityRenderer::visible(const Camera3D&, const Vector3& c, float raio, float distMax) const {
    const Vector3 v = Vector3Subtract(c, camPos_);
    const float z = Vector3DotProduct(v, camFwd_);
    if (z < -raio) return false;
    if (Vector3Length(v) - raio > distMax) return false;
    const float x = std::fabs(Vector3DotProduct(v, camRight_));
    const float y = std::fabs(Vector3DotProduct(v, camUp_));
    if (x > z * tanH_ + raio * std::sqrt(1.0f + tanH_ * tanH_)) return false;
    if (y > z * tanV_ + raio * std::sqrt(1.0f + tanV_ * tanV_)) return false;
    return true;
}

namespace {
Matrix transformacaoModelo(const Model& m, const ModelDef& def, Vector3 pos, float yaw) {
    const Matrix t = MatrixMultiply(MatrixMultiply(MatrixScale(def.escala, def.escala, def.escala),
                                                   MatrixRotateY(yaw + def.frenteYaw)),
                                    MatrixTranslate(pos.x, pos.y, pos.z));
    return MatrixMultiply(m.transform, t);
}
bool ehVidro(const ModelDef& def, int malha) {
    return std::find(def.vidro.begin(), def.vidro.end(), malha) != def.vidro.end();
}
} // namespace

void CityRenderer::drawModel(const std::string& id, Vector3 pos, float yaw, Environment& env, float emissivo,
                             bool semVidro, float giroRodas, float esterco) {
    if (!loaded_ || !defs_) return;
    const ModelDef* def = defs_->findModel(id);
    Model* m = def ? getModel(id, *defs_, env) : nullptr;
    if (!m) return;
    env.setEmissive(emissivo);
    const Matrix final = transformacaoModelo(*m, *def, pos, yaw);
    for (int i = 0; i < m->meshCount; ++i) {
        if (semVidro && ehVidro(*def, i)) continue;
        Matrix t = final;
        for (const WheelDef& r : def->rodas) {
            if (std::find(r.malhas.begin(), r.malhas.end(), i) == r.malhas.end()) continue;
            // Em volta do centro da roda: primeiro rola no eixo, depois esterça.
            const Matrix giro = MatrixMultiply(MatrixRotateX(giroRodas), MatrixRotateY(r.esterca ? esterco : 0.0f));
            t = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixTranslate(-r.centro.x, -r.centro.y, -r.centro.z), giro),
                                              MatrixTranslate(r.centro.x, r.centro.y, r.centro.z)),
                               final);
            break;
        }
        DrawMesh(m->meshes[i], m->materials[m->meshMaterial[i]], t);
    }
    env.setEmissive(0.0f);
}

bool CityRenderer::glassBounds(const std::string& id, Environment& env, BoundingBox& caixa) {
    if (!loaded_ || !defs_) return false;
    const ModelDef* def = defs_->findModel(id);
    Model* m = def && !def->vidro.empty() ? getModel(id, *defs_, env) : nullptr;
    if (!m) return false;
    const Matrix t = transformacaoModelo(*m, *def, Vector3{0, 0, 0}, 0.0f);
    bool achou = false;
    for (const int i : def->vidro) {
        if (i < 0 || i >= m->meshCount) continue;
        const BoundingBox b = GetMeshBoundingBox(m->meshes[i]);
        for (int k = 0; k < 8; ++k) {
            const Vector3 p = Vector3Transform(
                Vector3{(k & 1) ? b.max.x : b.min.x, (k & 2) ? b.max.y : b.min.y, (k & 4) ? b.max.z : b.min.z}, t);
            caixa.min = achou ? Vector3Min(caixa.min, p) : p;
            caixa.max = achou ? Vector3Max(caixa.max, p) : p;
            achou = true;
        }
    }
    return achou;
}

namespace {
CityRenderer::Lamps lerLampadas(const Model& m, const Matrix& t, const std::vector<int>& malhas,
                                const std::vector<Vec3>& pontos, bool frente) {
    CityRenderer::Lamps saida;
    for (const Vec3& p : pontos) saida.centros.push_back(Vector3Transform(Vector3{p.x, p.y, p.z}, t));
    std::vector<Vector3> todos;
    for (const int i : malhas) {
        if (i < 0 || i >= m.meshCount || !m.meshes[i].vertices) continue;
        const Mesh& malha = m.meshes[i];
        for (int k = 0; k < malha.triangleCount * 3; ++k) {
            const int v = (malha.indices ? malha.indices[k] : k) * 3;
            todos.push_back(Vector3Transform(
                Vector3{malha.vertices[v], malha.vertices[v + 1], malha.vertices[v + 2]}, t));
        }
    }
    if (todos.empty()) return saida;
    const float sinal = frente ? 1.0f : -1.0f;
    float ponta = -1e9f;
    for (const Vector3& p : todos) ponta = std::max(ponta, p.z * sinal);
    // Centro de cada lado, pesado pela área. A faixa do meio (terceira luz de freio)
    // acende, mas não puxa o centro.
    Vector3 soma[2]{};
    float area[2]{};
    for (size_t k = 0; k + 2 < todos.size(); k += 3) {
        const Vector3 a = todos[k], b = todos[k + 1], c = todos[k + 2];
        // O vermelho do giroflex da viatura usa o mesmo material: só vale a ponta do carro.
        if (std::max({a.z * sinal, b.z * sinal, c.z * sinal}) < ponta - 0.5f) continue;
        saida.triangulos.insert(saida.triangulos.end(), {a, b, c});
        if (std::min({std::fabs(a.x), std::fabs(b.x), std::fabs(c.x)}) < 0.2f) continue;
        const float s = Vector3Length(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        const int lado = a.x < 0.0f ? 0 : 1;
        soma[lado] = Vector3Add(soma[lado], Vector3Scale(Vector3Add(Vector3Add(a, b), c), s / 3.0f));
        area[lado] += s;
    }
    for (int lado = 0; lado < 2; ++lado) {
        if (area[lado] > 1e-6f) saida.centros.push_back(Vector3Scale(soma[lado], 1.0f / area[lado]));
    }
    return saida;
}
} // namespace

const CityRenderer::VehicleLamps& CityRenderer::vehicleLamps(const std::string& id, Environment& env) {
    const auto it = lamps_.find(id);
    if (it != lamps_.end()) return it->second;
    VehicleLamps l;
    const ModelDef* def = loaded_ && defs_ ? defs_->findModel(id) : nullptr;
    if (const Model* m = def ? getModel(id, *defs_, env) : nullptr) {
        const Matrix t = transformacaoModelo(*m, *def, Vector3{0, 0, 0}, 0.0f);
        l.farois = lerLampadas(*m, t, def->farois, def->farolPonto, true);
        l.lanternas = lerLampadas(*m, t, def->lanternas, def->lanternaPonto, false);
    }
    return lamps_.emplace(id, std::move(l)).first->second;
}

void CityRenderer::drawBox(const Matrix& transform, Color cor, Environment& env) {
    if (cubo_.vertexCount == 0) {
        cubo_ = GenMeshCube(1.0f, 1.0f, 1.0f);
        matCubo_ = LoadMaterialDefault();
    }
    matCubo_.shader = env.opaqueShader();
    matCubo_.maps[MATERIAL_MAP_DIFFUSE].color = cor;
    DrawMesh(cubo_, matCubo_, transform);
}

void CityRenderer::drawGlass(const std::string& id, Vector3 pos, float yaw, Environment& env) {
    if (!loaded_ || !defs_) return;
    const ModelDef* def = defs_->findModel(id);
    Model* m = def && !def->vidro.empty() ? getModel(id, *defs_, env) : nullptr;
    if (!m) return;
    const Matrix final = transformacaoModelo(*m, *def, pos, yaw);
    for (const int i : def->vidro) {
        if (i < 0 || i >= m->meshCount) continue;
        Material& mat = m->materials[m->meshMaterial[i]];
        const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = Color{90, 140, 190, 70};
        DrawMesh(m->meshes[i], mat, final);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
    }
}

void CityRenderer::setView(const Camera3D& cam) {
    camPos_ = cam.position;
    camFwd_ = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    camRight_ = Vector3Normalize(Vector3CrossProduct(camFwd_, cam.up));
    camUp_ = Vector3CrossProduct(camRight_, camFwd_);
    const float aspecto = static_cast<float>(GetScreenWidth()) / static_cast<float>(std::max(1, GetScreenHeight()));
    tanV_ = std::tan(cam.fovy * DEG2RAD * 0.5f);
    tanH_ = tanV_ * aspecto;
}

void CityRenderer::draw(const Camera3D& cam, Environment& env, float tempo) {
    if (!loaded_) return;
    setView(cam);

    // Chão.
    env.setEmissive(0.0f);
    for (const GroundLayer& g : ground_) {
        env.setWet(g.wet * molhado_);
        DrawMesh(g.mesh, g.material, MatrixIdentity());
    }
    env.setWet(0.0f);

    // Instâncias.
    stats_.desenhadas = 0;
    for (const Instance& inst : instances_) {
        if (!visible(cam, inst.centro, inst.raio, inst.distMax)) continue;
        ++stats_.desenhadas;
        env.setEmissive(inst.emissivo);
        Model& m = *inst.model;
        const bool tinge = inst.tinta.r != 255 || inst.tinta.g != 255 || inst.tinta.b != 255;
        for (int i = 0; i < m.meshCount; ++i) {
            Material& mat = m.materials[m.meshMaterial[i]];
            const Color original = mat.maps[MATERIAL_MAP_DIFFUSE].color;
            if (tinge) {
                mat.maps[MATERIAL_MAP_DIFFUSE].color =
                    Color{static_cast<unsigned char>(original.r * inst.tinta.r / 255),
                          static_cast<unsigned char>(original.g * inst.tinta.g / 255),
                          static_cast<unsigned char>(original.b * inst.tinta.b / 255), original.a};
            }
            DrawMesh(m.meshes[i], mat, inst.transform);
            mat.maps[MATERIAL_MAP_DIFFUSE].color = original;
        }
    }
    env.setEmissive(0.0f);

    drawSigns(cam, env, tempo);
    drawGlows(cam, env, tempo);
}

void CityRenderer::drawSigns(const Camera3D& cam, Environment& env, float tempo) {
    Shader glow = env.glowShader();
    const int locAdd = GetShaderLocation(glow, "additive");
    const int locBoost = GetShaderLocation(glow, "boost");
    const float zero = 0.0f;
    const float boost = 1.7f;
    BeginShaderMode(glow);
    SetShaderValue(glow, locAdd, &zero, SHADER_UNIFORM_FLOAT);
    SetShaderValue(glow, locBoost, &boost, SHADER_UNIFORM_FLOAT);
    stats_.letreirosDesenhados = 0;
    for (const SignInstance& s : signs_) {
        // Só a face da frente (o verso do painel vertical é outro SignInstance).
        if (Vector3DotProduct(Vector3Subtract(camPos_, s.centro), s.normal) < 0.0f) continue;
        if (!visible(cam, s.centro, std::max(s.largura, s.altura), 220.0f)) continue;
        ++stats_.letreirosDesenhados;
        const float k = Environment::flickerAt(tempo, s.fase, s.tremor);
        rlSetTexture(s.textura);
        rlBegin(RL_QUADS);
        quadTex(s.cantos, scaleColor(s.cor, k, 255), 1.0f, 0.0f);
        rlEnd();
    }
    rlSetTexture(0);
    rlDrawRenderBatchActive();
    EndShaderMode();
}

void CityRenderer::drawGlows(const Camera3D& cam, Environment& env, float tempo) {
    Shader glow = env.glowShader();
    const int locAdd = GetShaderLocation(glow, "additive");
    const int locBoost = GetShaderLocation(glow, "boost");
    const float um = 1.0f;
    BeginShaderMode(glow);
    SetShaderValue(glow, locAdd, &um, SHADER_UNIFORM_FLOAT);
    SetShaderValue(glow, locBoost, &um, SHADER_UNIFORM_FLOAT);
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();

    // Halo atrás do texto dos letreiros.
    rlSetTexture(haloTex_.id);
    rlBegin(RL_QUADS);
    for (const SignInstance& s : signs_) {
        if (!visible(cam, s.centro, std::max(s.largura, s.altura) + 3.0f, 200.0f)) continue;
        const float k = Environment::flickerAt(tempo, s.fase, s.tremor);
        const Vector3 n = s.normal;
        const Vector3 r{n.z, 0.0f, -n.x};
        const Vector3 c = Vector3Add(s.centro, Vector3Scale(n, 0.08f));
        const Vector3 hr = Vector3Scale(r, s.largura * 0.5f + 3.0f);
        const Vector3 hu = {0.0f, s.altura * 0.5f + 2.6f, 0.0f};
        const Vector3 q[4] = {Vector3Add(Vector3Subtract(c, hr), hu), Vector3Subtract(Vector3Subtract(c, hr), hu),
                              Vector3Subtract(Vector3Add(c, hr), hu), Vector3Add(Vector3Add(c, hr), hu)};
        quadTex(q, scaleColor(s.cor, k, 200), 0.0f, 1.0f);
    }
    rlEnd();

    // Halo das lâmpadas (billboard) e cone de luz na chuva sob os postes.
    if (lights_) {
        for (const CityLight& l : *lights_) {
            const Vector3 p{l.pos.x, l.pos.y, l.pos.z};
            if (!visible(cam, p, 6.0f, 160.0f)) continue;
            const float k = Environment::flickerAt(tempo, l.fase, l.tremor);
            const Color cor = toColor(l.cor);
            if (l.poste) {
                const float s = 1.1f;
                const Vector3 hr = Vector3Scale(camRight_, s);
                const Vector3 hu = Vector3Scale(camUp_, s);
                const Vector3 q[4] = {Vector3Add(Vector3Subtract(p, hr), hu), Vector3Subtract(Vector3Subtract(p, hr), hu),
                                      Vector3Subtract(Vector3Add(p, hr), hu), Vector3Add(Vector3Add(p, hr), hu)};
                rlSetTexture(haloTex_.id);
                rlBegin(RL_QUADS);
                quadTex(q, scaleColor(cor, k, 230), 0.0f, 1.0f);
                rlEnd();

                // Cone: billboard cilíndrico do bulbo até o chão.
                Vector3 lado = Vector3CrossProduct({0, 1, 0}, Vector3Subtract(p, camPos_));
                if (Vector3Length(lado) < 1e-3f) continue;
                lado = Vector3Normalize(lado);
                const Vector3 base{p.x, 0.05f, p.z};
                const Vector3 cone[4] = {Vector3Add(p, Vector3Scale(lado, -0.35f)),
                                         Vector3Add(base, Vector3Scale(lado, -3.2f)),
                                         Vector3Add(base, Vector3Scale(lado, 3.2f)),
                                         Vector3Add(p, Vector3Scale(lado, 0.35f))};
                rlSetTexture(beamTex_.id);
                rlBegin(RL_QUADS);
                quadTex(cone, scaleColor(cor, k, 34), 0.0f, 1.0f);
                rlEnd();
            }
        }
    }
    rlSetTexture(0);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
    EndShaderMode();
}

void CityRenderer::drawColliders(const Camera3D& cam) const {
    for (const AABB& b : colliders_) {
        const Vec3 c = b.center();
        if (Vector3Distance({c.x, c.y, c.z}, cam.position) > 70.0f) continue;
        DrawBoundingBox(BoundingBox{{b.min.x, b.min.y, b.min.z}, {b.max.x, b.max.y, b.max.z}}, Color{0, 255, 120, 255});
    }
}

} // namespace warlock::fe
