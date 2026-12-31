#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "ui/Minimap.hpp"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// Mapa grande do mundo atual (tecla M): o mundo inteiro visto de cima, com o
// norte para cima. Usa as mesmas formas e marcadores do minimapa.
// Os lugares aparecem pela sigla; o nome inteiro, com o mouse em cima.
class MapScreen {
public:
    struct Rotulo {
        std::string nome;
        float x, z;
        Color cor;
    };
    struct Info {
        const Minimap* mapa = nullptr;
        std::vector<Minimap::Dot> pontos;
        std::vector<Rotulo> distritos;
        std::vector<Rotulo> lugares;  // [interiores] prédios com porta
        std::string titulo;
        float px = 0.0f, pz = 0.0f, playerYaw = 0.0f;
        float distancia = -1.0f;  // [rota] m até o destino marcado (< 0 = sem destino)
    };

    void draw(const Fonts& fonts, const Info& in, float tempo) const;
    // [rota] Ponto (x, z) do mundo sob o cursor; em cima de um lugar com sigla,
    // a porta dele. false fora do mapa.
    bool pointAt(const Fonts& fonts, const Info& in, Vector2 cursor, Vector2& mundo) const;
};

} // namespace warlock::fe::ui
