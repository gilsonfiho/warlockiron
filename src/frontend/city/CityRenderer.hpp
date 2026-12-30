#pragma once

#include <map>
#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "raylib.h"
#include "render/Environment.hpp"

namespace warlock::fe {

// Desenha a cidade gerada pelo backend: chão (asfalto, calçadas, grama) em
// malhas planas com UV repetido, faixas de rua, instâncias dos .glb (cada
// modelo carregado uma vez) com culling por distância e frustum, letreiros
// neon com texto em RenderTexture e halos/cones de luz na chuva.
class CityRenderer {
public:
    struct Stats {
        int instancias = 0;
        int desenhadas = 0;
        int letreiros = 0;
        int letreirosDesenhados = 0;
        int modelos = 0;
    };

    CityRenderer() = default;
    ~CityRenderer();
    CityRenderer(const CityRenderer&) = delete;
    CityRenderer& operator=(const CityRenderer&) = delete;

    void load(const std::string& assetsDir, const CityLayout& city, const CityDefs& defs,
              Environment& env);
    void unload();

    // Dentro de BeginMode3D, depois de env.beginFrame.
    void draw(const Camera3D& cam, Environment& env, float tempo);
    void drawColliders(const Camera3D& cam) const;
    // [interiores] Letreiros além dos da cidade (fachadas e salas dos prédios com porta). Troca a
    // lista anterior e tira os letreiros da cidade que ficariam por cima dos novos.
    void setExtraSigns(const std::vector<NeonSign>& letreiros);
    // Só os letreiros, sem a cidade (dentro de uma sala).
    void drawSignsOnly(const Camera3D& cam, Environment& env, float tempo);
    // Textura de assets/textures (carregada uma vez).
    Texture2D texture(const std::string& nome) { return getTexture(nome); }
    // [veiculos] Desenha um modelo do catálogo (carregado uma vez) com a
    // transformação dada (escala e frente_yaw do catálogo já aplicadas aqui).
    // `giroRodas` e `esterco` (rad) movem as rodas que o modelo tiver separadas.
    // Com `semVidro`, as malhas de vidro ficam de fora para drawGlass, depois de
    // quem está dentro.
    void drawModel(const std::string& id, Vector3 pos, float yaw, Environment& env, float emissivo = 0.0f,
                   bool semVidro = false, float giroRodas = 0.0f, float esterco = 0.0f);
    // [motorista] Só os vidros, translúcidos (com blend ligado e sem escrever profundidade).
    void drawGlass(const std::string& id, Vector3 pos, float yaw, Environment& env);

    // [motorista] Caixa dos vidros de um modelo, em metros e no espaço do veículo
    // (é o tamanho da cabine). Falso se o modelo não tem vidro separado.
    bool glassBounds(const std::string& id, Environment& env, BoundingBox& caixa);
    // [farol] Luzes de um veículo tiradas da malha do próprio modelo, em metros e no
    // espaço do veículo: os triângulos da lente (para acender) e o centro de cada lâmpada
    // (para o halo e o facho). Modelo sem malha de luz tem só o centro.
    struct Lamps {
        std::vector<Vector3> triangulos;
        std::vector<Vector3> centros;
    };
    struct VehicleLamps {
        Lamps farois, lanternas;
    };
    const VehicleLamps& vehicleLamps(const std::string& id, Environment& env);
    // [farol] Mancha radial macia, para brilhos aditivos.
    const Texture2D& haloTexture() const { return haloTex_; }
    // Facho macio: forte em v = 0, some no fim e nas laterais.
    const Texture2D& beamTexture() const { return beamTex_; }
    // [motorista] Bloco iluminado pela cena (peças do interior dos carros).
    void drawBox(const Matrix& transform, Color cor, Environment& env);

    const Stats& stats() const { return stats_; }

private:
    struct ModelEntry {
        Model model{};
        bool fallback = false;
    };
    struct Instance {
        Model* model = nullptr;
        Matrix transform{};
        Vector3 centro{};
        float raio = 1.0f;
        float distMax = 200.0f;
        Color tinta{255, 255, 255, 255};
        float emissivo = 0.0f;
    };
    struct GroundLayer {
        Mesh mesh{};
        Material material{};
        float wet = 0.0f;
        bool ok = false;
    };
    struct SignInstance {
        unsigned int textura = 0;
        Vector3 cantos[4]{};   // TL, BL, BR, TR
        Vector3 centro{};
        Vector3 normal{};
        float largura = 1.0f;
        float altura = 1.0f;
        Color cor{};
        float fase = 0.0f;
        float tremor = 0.0f;
    };
    struct SignTexture {
        RenderTexture2D rt{};
        float aspecto = 1.0f;  // largura / altura
    };

    Model* getModel(const std::string& id, const CityDefs& defs, Environment& env);
    Texture2D getTexture(const std::string& nome);
    void buildGround(const CityLayout& city, Environment& env);
    void buildSigns(const std::vector<NeonSign>& letreiros);
    void setView(const Camera3D& cam);
    SignTexture& signTexture(const std::string& texto, bool vertical);
    bool visible(const Camera3D& cam, const Vector3& c, float raio, float distMax) const;
    void drawSigns(const Camera3D& cam, Environment& env, float tempo);
    void drawGlows(const Camera3D& cam, Environment& env, float tempo);

    std::string assetsDir_;
    const CityDefs* defs_ = nullptr;  // [veiculos]
    std::map<std::string, ModelEntry> models_;
    std::map<std::string, VehicleLamps> lamps_;  // [farol]
    Mesh cubo_{};  // [motorista] cubo unitário das peças do interior
    Material matCubo_{};
    std::map<std::string, Texture2D> textures_;
    std::map<std::string, SignTexture> signTextures_;
    std::vector<Instance> instances_;
    std::vector<GroundLayer> ground_;
    std::vector<SignInstance> signs_;
    size_t signsCidade_ = 0;  // os primeiros são da cidade; o resto veio de setExtraSigns
    std::vector<AABB> colliders_;
    const std::vector<CityLight>* lights_ = nullptr;
    Font signFont_{};
    bool ownsFont_ = false;
    Texture2D haloTex_{};
    Texture2D beamTex_{};
    float molhado_ = 0.8f;
    bool loaded_ = false;
    Stats stats_;

    // Frustum do frame atual.
    Vector3 camPos_{}, camFwd_{}, camRight_{}, camUp_{};
    float tanV_ = 1.0f, tanH_ = 1.0f;
};

} // namespace warlock::fe
