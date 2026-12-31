#pragma once

#include <vector>

#include "raylib.h"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// Minimapa no canto: vista de cima que gira com a câmera (para cima = para
// onde a câmera olha), quarteirões/ruas coloridos por distrito, prédios,
// seta do jogador e pontos dos NPCs. Os dados vêm de quem conhece o mundo
// (o Game monta as formas a partir do CityLayout).
// [rota] Traço e alfinete do destino, iguais no minimapa e no mapa grande (coordenadas de tela).
void drawRoute(const std::vector<Vector2>& pontos, float espessura);
void drawPin(Vector2 p, float r, Color c);

class Minimap {
public:
    struct Shape {
        float x0, z0, x1, z1;  // retângulo no plano XZ (m)
        Color cor;
    };
    struct Dot {
        float x, z;
        Color cor;
        float raio = 1.0f;  // multiplicador
        bool portal = false;  // [portais] anel em vez de ponto
        bool porta = false;   // [interiores] quadrado: prédio em que dá para entrar
        bool objetivo = false;  // [missoes] losango que fica na borda quando o alvo está longe
        bool destino = false;   // [rota] alfinete do ponto marcado no mapa; também fica na borda
    };

    float alcance = 90.0f;  // metros do centro à borda
    std::vector<Vector2> rota;  // [rota] (x, z) do jogador ao destino; o mapa grande (M) usa a mesma

    void clear() { formas_.clear(); }
    void addShape(const Shape& s) { formas_.push_back(s); }
    bool empty() const { return formas_.empty(); }
    const std::vector<Shape>& formas() const { return formas_; }  // o mapa grande (M) usa as mesmas

    // cameraYaw: para onde a câmera olha; playerYaw: para onde o jogador olha.
    void draw(const Fonts& fonts, Rectangle area, float px, float pz, float playerYaw, float cameraYaw,
              const std::vector<Dot>& pontos, const char* rotulo, Color corRotulo, float tempo) const;

private:
    std::vector<Shape> formas_;
};

} // namespace warlock::fe::ui
