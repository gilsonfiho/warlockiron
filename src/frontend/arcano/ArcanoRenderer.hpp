#pragma once

#include <string>
#include <vector>

#include "arcano/ArcaneParticles.hpp"
#include "arcano/ArcanoDefs.hpp"
#include "arcano/ArcanoLayout.hpp"
#include "arcano/ArcanoTextures.hpp"
#include "city/CityLayout.hpp"
#include "raylib.h"
#include "render/Environment.hpp"

namespace warlock::fe {

// Camada arcana da cidade (cyberpunk + magia): círculos de runas girando no
// chão, glifos holográficos, cristais flutuantes, portais com vórtice,
// partículas mágicas, auras de NPC e o círculo de conjuração do diálogo.
// As posições vêm do backend (generateArcano); aqui só se desenha, tudo com
// culling por distância e blending aditivo.
//
// Ordem no frame (dentro do BeginMode3D):
//   arcano.pushLights(env, cam, t);   // antes de env.beginFrame
//   env.beginFrame(...); cidade...
//   arcano.drawSolid(cam, env, t);    // cristais e anéis dos portais (iluminados)
//   personagens...
//   arcano.drawGlow(cam, env, t);     // runas, glifos, vórtices, partículas (aditivo)
class ArcanoRenderer {
public:
    struct AuraSource {
        Vector3 pos{};      // pés do NPC
        Color cor{150, 90, 255, 255};
        float altura = 1.7f;
    };
    struct Stats {
        int runas = 0;
        int glifos = 0;
        int cristais = 0;
        int portais = 0;
        int particulas = 0;
        int luzes = 0;
    };

    // [fendas] Portal instável: o anel pulsa e brilha na cor da fenda. `portal` é o índice em
    // layout().portais; intensidade vai de 0 (calmo) a 1 (fenda recém-aberta).
    struct PortalAlert {
        int portal = -1;
        Color cor{255, 80, 80, 255};
        float intensidade = 1.0f;
    };

    ArcanoRenderer() = default;
    ~ArcanoRenderer();
    ArcanoRenderer(const ArcanoRenderer&) = delete;
    ArcanoRenderer& operator=(const ArcanoRenderer&) = delete;

    // [eldoria] `extras`: portais fixos do mundo (o portal-âncora de Eldoria), além dos gerados.
    void load(const CityLayout& city, const ArcanoDefs& defs, uint64_t seed, Environment& env,
              const std::vector<Portal>& extras = {});
    void unload();
    bool loaded() const { return loaded_; }

    // Avança partículas e emissores (uma vez por frame, com a câmera ativa).
    void update(float dt, const Camera3D& cam, float tempo);
    // Fontes de aura de NPC deste frame (já filtradas por quem tem aura).
    void setAuras(const std::vector<AuraSource>& auras) { auras_ = auras; }
    // [fendas] Portais instáveis deste frame (vazio = todos calmos).
    void setPortalAlerts(const std::vector<PortalAlert>& alertas) { alertas_ = alertas; }
    // Círculo de runas + surto de partículas ao abrir um diálogo; endCast faz o fade.
    void beginCast(Vector3 pos, Color a, Color b);
    void endCast();

    void pushLights(Environment& env, const Camera3D& cam, float tempo);
    void drawSolid(const Camera3D& cam, Environment& env, float tempo);
    void drawGlow(const Camera3D& cam, Environment& env, float tempo);

    const Stats& stats() const { return stats_; }
    const ArcanoLayout& layout() const { return layout_; }

private:
    struct View {
        Vector3 pos{}, fwd{}, right{}, up{};
    };
    struct Cast {
        bool ativo = false;
        bool existe = false;
        float idade = 0.0f;
        float saida = 0.0f;
        Vector3 pos{};
        Color a{}, b{};
        float acumulador = 0.0f;
    };

    View makeView(const Camera3D& cam) const;
    float fadeDist(const Vector3& p, const View& v, float distMax, float margem = 0.0f) const;
    void drawRunePass(const View& v, float tempo);
    void drawGlyphPass(const View& v, float tempo);
    void drawBillboards(const View& v, float tempo);
    void drawPortalVortex(const View& v, Environment& env, float tempo);
    float densidadeVagalumes(const Vector3& p, Color* cor);

    bool loaded_ = false;
    const CityLayout* city_ = nullptr;
    ArcanoDefs defs_;
    ArcanoLayout layout_;
    std::vector<PortalAlert> alertas_;  // [fendas]
    const PortalAlert* alertaDe(size_t portal) const;
    ArcanoTextures tex_;
    ArcaneParticles particles_;
    Mesh cristalMesh_{};
    Mesh toroMesh_{};
    Material material_{};
    Shader portalShader_{};
    int locPortalB_ = -1, locPortalTime_ = -1, locPortalFase_ = -1, locPortalView_ = -1;

    std::vector<AuraSource> auras_;
    Cast cast_;
    Stats stats_;
    float tempo_ = 0.0f;
    float acumVagalume_ = 0.0f;
    Camera3D camAtual_{};
    unsigned int rng_ = 777u;
    float rand01();
    // Reutilizados a cada frame para não alocar.
    struct RuneDraw {
        Vector3 c{};
        float raio = 1.0f;
        float ang = 0.0f;
        int variante = 0;
        Color c1{}, c2{};
        float alfa = 1.0f;
    };
    std::vector<RuneDraw> runesDraw_;
};

} // namespace warlock::fe
