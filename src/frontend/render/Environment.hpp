#pragma once

#include <vector>

#include "arcano/ArcanoDefs.hpp"
#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "raylib.h"

namespace warlock::fe {

// Iluminação noturna da cidade: shader com luz ambiente azulada, luz da lua,
// várias luzes pontuais coloridas (as mais próximas da câmera a cada frame),
// névoa exponencial com a cor do céu, emissivo e brilho molhado no chão.
// Também desenha o céu em gradiente e a chuva.
//
// Uso por outras features (personagens, NPCs):
//   env.apply(model);            // troca o shader de todos os materiais
//   Shader s = env.litShader();  // ou aplique manualmente
class Environment {
public:
    static constexpr int kMaxLights = 16;

    Environment() = default;
    ~Environment();
    Environment(const Environment&) = delete;
    Environment& operator=(const Environment&) = delete;

    void load(const AmbienceDefs& ambiente);
    // [valduria] Troca o ambiente (céu, névoa, luzes, chuva) sem recompilar os shaders.
    void setAmbience(const AmbienceDefs& ambiente);
    void unload();
    bool loaded() const { return loaded_; }

    // Shader iluminado com recorte de alfa (serve para qualquer modelo).
    Shader litShader() const { return lit_; }
    // Variante sem recorte de alfa, mais barata para prédios e chão.
    Shader opaqueShader() const { return opaque_; }
    Shader glowShader() const { return glow_; }
    // Aplica o shader iluminado em todos os materiais do modelo.
    void apply(Model& model) const;

    // Luzes fixas da cidade (o Environment guarda só o ponteiro).
    void setStaticLights(const std::vector<CityLight>* luzes) { staticLights_ = luzes; }
    // Luz extra só neste frame (magia, faróis...). Chamar antes de beginFrame.
    void pushDynamicLight(Vector3 pos, Color cor, float raio, float intensidade);

    void update(float dt, const Camera3D& cam);
    // Escolhe as luzes do frame e envia os uniforms. Chamar após BeginMode3D.
    void beginFrame(const Camera3D& cam, float tempo);

    // Valores por desenho (afetam o próximo DrawMesh com o litShader).
    void setEmissive(float e);
    void setWet(float w);

    // [arcano] aurora mágica e faixa dourada no horizonte (desligada por padrão).
    void setAurora(const AuroraDefs& aurora, bool ligada) {
        aurora_ = aurora;
        auroraOn_ = ligada && aurora.ativa;
    }
    void drawSky(const Camera3D& cam) const;  // 2D, antes do BeginMode3D
    void drawRain(const Camera3D& cam) const; // dentro do modo 3D, depois do opaco

    Color fogColor() const { return fogColor_; }
    float fogDensity() const { return fogDensity_; }
    float time() const { return time_; }
    // Intensidade (0..1+) de uma luz com pulsação/tremor no tempo atual.
    static float flickerAt(float tempo, float fase, float tremor);

private:
    struct Drop {
        Vector3 pos;
        float vel;
    };
    struct ActiveLight {
        Vector3 pos;
        Vector3 cor;
        float raio;
        float intensidade;
        float dist;
    };

    void setLit(const char* nome, const void* valor, int tipo, int n = 1);
    void drawAurora(const Camera3D& cam, int hy) const;  // [arcano]
    void drawMoonsAndStars(const Camera3D& cam) const;   // [valduria]

    Shader lit_{};
    Shader opaque_{};
    Shader glow_{};
    bool loaded_ = false;
    AmbienceDefs amb_{};
    AuroraDefs aurora_{};
    bool auroraOn_ = false;
    Color fogColor_{26, 23, 51, 255};
    float fogDensity_ = 0.0115f;
    float time_ = 0.0f;
    float emissive_ = -1.0f;
    float wet_ = -1.0f;

    int glowViewPos_ = -1;

    const std::vector<CityLight>* staticLights_ = nullptr;
    std::vector<ActiveLight> dynamic_;
    std::vector<ActiveLight> scratch_;
    std::vector<Drop> drops_;
    Vector3 rainCenter_{};
};

} // namespace warlock::fe
