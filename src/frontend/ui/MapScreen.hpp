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
    };

    void draw(const Fonts& fonts, const Info& in, float tempo) const;
};

} // namespace warlock::fe::ui
