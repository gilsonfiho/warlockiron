#pragma once

#include <cstdint>
#include <vector>

#include "arcano/ArcanoDefs.hpp"
#include "city/CityLayout.hpp"

namespace warlock {

// Círculo de runas girando no chão (cruzamentos, praças, pátios).
struct RuneCircle {
    Vec3 pos;                // centro, já na altura do chão + folga
    float raio = 3.0f;
    float velocidade = 0.3f; // rad/s do anel externo (o interno gira ao contrário)
    Rgb cor;
    Rgb cor2;
    float fase = 0.0f;
    int variante = 0;        // escolhe a textura do anel
    int distrito = 0;
};

// Glifo holográfico flutuando numa fachada ou ao lado de um letreiro.
struct FloatingGlyph {
    Vec3 pos;                // centro
    Vec3 normal;             // horizontal: para onde a face olha
    float tamanho = 1.2f;    // lado do quadrado, em m
    int glifo = 0;          // índice no atlas
    Rgb cor;
    float fase = 0.0f;
    int distrito = 0;
};

// Cristal flutuante: gira e balança em torno de `pos`.
struct Crystal {
    Vec3 pos;                // centro do cristal (já no ar)
    float escala = 1.0f;     // altura aproximada em m
    float giro = 0.8f;       // rad/s
    Rgb cor;
    float fase = 0.0f;
    int distrito = 0;
};

// Portal: anel luminoso em pé, com vórtice animado.
struct Portal {
    Vec3 pos;                // centro do anel (acima do chão)
    float yaw = 0.0f;
    float raio = 1.5f;
    Rgb corA;
    Rgb corB;
    float fase = 0.0f;
    int distrito = 0;
    float instavel = 0.0f;   // [portais] 0..1: tremor do brilho (portal instável)
    bool selado = false;     // [portais] apagado: sem vórtice nem brilho forte
};

// Tudo o que a camada arcana põe na cidade, gerado só do seed (sem raylib).
struct ArcanoLayout {
    std::vector<RuneCircle> runas;
    std::vector<FloatingGlyph> glifos;
    std::vector<Crystal> cristais;
    std::vector<Portal> portais;
};

// Mesmo seed + mesma cidade + mesmo arcano.json => mesmo resultado.
ArcanoLayout generateArcano(const CityLayout& city, const ArcanoDefs& defs, uint64_t seed);

} // namespace warlock
