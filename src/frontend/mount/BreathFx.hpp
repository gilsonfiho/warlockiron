#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "entity/Entity.hpp"
#include "mount/Mount.hpp"
#include "raylib.h"
#include "world/World.hpp"

namespace warlock::fe {

class Environment;

// [sopro] Visual do sopro de fogo (issue #178): brasas puxadas para a boca no preparo, jato de
// chamas que esfria de amarelo a fumaça, fogo que se espalha onde bate, chão chamuscado, alvos em
// chamas e luz que treme no cenário. A textura é gerada em código (sem arquivo de terceiros).
class BreathFx {
public:
    void load();
    void unload();
    void reset();
    // boca e dir vêm do osso da cabeça (MountRenderer::mouth); def nulo = ninguém soprando.
    void update(float dt, const World& world, const Entity* e, const BreathDef* def, Vector3 boca, Vector3 dir);
    void ignite(EntityId alvo) { emChamas_[alvo] = 3.5f; }  // o jato acertou esse alvo
    void pushLights(Environment& env, float tempo) const;   // antes de Environment::beginFrame
    void draw(const Camera3D& cam) const;                    // dentro do modo 3D, depois do opaco

private:
    enum class Kind : uint8_t { Fogo, Fumaca, Brasa, Sucao };
    struct Particula {
        Vector3 pos{};
        Vector3 vel{};
        float t = 0.0f;
        float vida = 1.0f;
        float r0 = 0.2f, r1 = 1.0f;  // raio ao nascer e ao morrer
        float giro = 0.0f, velGiro = 0.0f;
        float limite = 1e9f;         // m até bater na parede
        float alto = 1.0f;           // proporção altura/largura (labareda em pé > 1)
        uint8_t quadro = 0;
        Kind tipo = Kind::Fogo;
    };
    struct Brasido {  // chão que continua queimando
        Vector3 pos{};
        float t = 0.0f;
        float raio = 1.0f;
        float resto = 0.0f;
    };

    float rnd();                      // 0..1
    float rnd(float a, float b) { return a + (b - a) * rnd(); }
    void add(const Particula& p);
    void jet(const BreathState& s, const BreathDef& d, Vector3 boca, Vector3 dir, float dt);
    void impact(const World& world, const BreathState& s, const BreathDef& d, Vector3 boca, Vector3 dir, float dt);
    void flame(Vector3 pos, float espalha, float tamanho, float sobe);

    Texture2D atlas_{};
    std::vector<Particula> ps_;
    std::vector<Brasido> chao_;
    std::map<EntityId, float> emChamas_;
    std::map<EntityId, float> restoChamas_;
    float restoJato_ = 0.0f, restoImpacto_ = 0.0f, restoSucao_ = 0.0f, restoFumaca_ = 0.0f;
    float brilho_ = 0.0f;       // 0..1: luz na boca
    float forcaJato_ = 0.0f;    // 0..1: luz ao longo do jato
    float fumegando_ = 0.0f;    // s de fumaça na boca depois do sopro
    float alcance_ = 0.0f;
    Vector3 boca_{};
    Vector3 dir_{0, 0, 1};
    Color cor_{255, 120, 30, 255};
    uint32_t semente_ = 0x178F06u;
};

} // namespace warlock::fe
