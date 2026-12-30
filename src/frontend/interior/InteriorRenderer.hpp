#pragma once

#include <vector>

#include "city/CityRenderer.hpp"
#include "interior/Interior.hpp"
#include "raylib.h"
#include "render/Environment.hpp"

namespace warlock::fe {

// [interiores] Desenha a porta dos prédios em que dá para entrar e a sala por dentro (#180).
// Modelos, texturas e letreiros são os do CityRenderer da cidade.
class InteriorRenderer {
public:
    ~InteriorRenderer() { unload(); }
    void unload();

    // Sites do mundo atual (chamar sempre que o mundo for refeito).
    void setSites(const std::vector<InteriorSite>& sites);
    // Letreiros das fachadas e das salas, para CityRenderer::setExtraSigns.
    static std::vector<NeonSign> signs(const std::vector<InteriorSite>& sites);

    // Antes de env.beginFrame. `dentro` = índice da sala onde o jogador está, ou -1.
    void pushLights(Environment& env, const Camera3D& cam, float tempo, int dentro) const;
    void drawDoors(const Camera3D& cam, CityRenderer& city, Environment& env, int alvo, float tempo) const;
    void drawRoom(int i, CityRenderer& city, Environment& env, bool saida, float tempo);

private:
    struct Casca {
        Mesh piso{}, parede{}, teto{};
    };
    void drawDoor(const Vec3& pe, float yaw, Color cor, Color vidro, bool destaque, CityRenderer& city, Environment& env,
                  float tempo) const;

    std::vector<InteriorSite> sites_;
    std::vector<Casca> cascas_;
    Material material_{};
    bool temMaterial_ = false;
};

} // namespace warlock::fe
