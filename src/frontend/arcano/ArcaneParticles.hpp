#pragma once

#include <cstddef>
#include <vector>

#include "raylib.h"

namespace warlock::fe {

// Pool fixo de partículas mágicas (billboards aditivos): vagalumes, poeira
// brilhante, faíscas, auras e surtos. Sem alocação por frame: o pool é um
// buffer circular que reaproveita a partícula mais antiga.
class ArcaneParticles {
public:
    enum class Kind : unsigned char { Vagalume, Poeira, Faisca, Aura, Espiral };

    struct Particle {
        Vector3 pos{};
        Vector3 vel{};
        Color cor{255, 255, 255, 255};
        float vida = 0.0f;      // restante (s)
        float vidaTotal = 1.0f;
        float tamanho = 0.1f;   // metade do lado do quad (m)
        float fase = 0.0f;
        // Espiral: gira em torno de (cx, cz).
        float cx = 0.0f, cz = 0.0f, ang = 0.0f, raio = 0.0f, velAng = 0.0f;
        Kind tipo = Kind::Poeira;
    };

    void init(int capacidade);
    void clear();

    void spawn(const Particle& p);
    // Surto radial de faíscas a partir de `pos`.
    void burst(Vector3 pos, int n, Color a, Color b, float velocidade, float subida);

    void update(float dt);
    // Dentro do modo 3D com o glowShader ativo, blending aditivo e sem escrita de profundidade.
    void draw(const Camera3D& cam, Texture2D ponto, float distMax) const;

    int vivas() const { return vivas_; }
    int capacidade() const { return static_cast<int>(pool_.size()); }

private:
    std::vector<Particle> pool_;
    size_t proximo_ = 0;
    int vivas_ = 0;
    unsigned int rng_ = 12345u;
    float rand01();
};

} // namespace warlock::fe
