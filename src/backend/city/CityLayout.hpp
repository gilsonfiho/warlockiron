#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "core/Math.hpp"
#include "core/Random.hpp"

namespace warlock {

class World;

// Retângulo no plano XZ.
struct RectXZ {
    float x0 = 0.0f;
    float z0 = 0.0f;
    float x1 = 0.0f;
    float z1 = 0.0f;

    float width() const { return x1 - x0; }
    float depth() const { return z1 - z0; }
    Vec3 center() const { return {(x0 + x1) * 0.5f, 0.0f, (z0 + z1) * 0.5f}; }
    bool contains(const Vec3& p) const { return p.x >= x0 && p.x <= x1 && p.z >= z0 && p.z <= z1; }
    bool overlaps(const AABB& b) const {
        return b.min.x < x1 && b.max.x > x0 && b.min.z < z1 && b.max.z > z0;
    }
};

enum class PlacementKind : uint8_t { Predio, Prop, Carro, Poste, Vegetacao, Horizonte };

// Uma instância de modelo na cidade.
struct Placement {
    std::string modelo;      // id em modelos_cidade.json
    PlacementKind tipo = PlacementKind::Prop;
    Vec3 pos;                // origem do modelo (pés em y = pos.y)
    float yaw = 0.0f;        // radianos, já inclui frente_yaw do modelo
    Vec3 escala{1, 1, 1};    // escala final (já multiplicada pela do catálogo)
    AABB caixa;              // caixa visual em metros (para culling)
    bool colide = false;
    AABB colisao;            // caixa de colisão, se colide
    std::vector<AABB> relevo;  // [#128] telhado em partes; substitui 'colisao' na física
    int distrito = 0;        // índice em CityLayout::distritos
    Rgb tinta{255, 255, 255};
    float emissivo = 0.0f;   // brilho próprio (vegetação bioluminescente)
};

// Letreiro neon numa fachada. pos é o centro do painel; ele olha para normal.
struct NeonSign {
    Vec3 pos;
    Vec3 normal;             // direção para onde o texto olha (horizontal)
    float largura = 3.0f;
    float altura = 1.0f;
    bool vertical = false;   // texto empilhado em coluna
    std::string texto;
    Rgb cor;
    float fase = 0.0f;       // fase da pulsação
    float tremor = 0.0f;     // 0..1: chance de piscar (lâmpada velha)
    int distrito = 0;
};

// Luz pontual colorida (postes, letreiros, postes bioluminescentes).
struct CityLight {
    Vec3 pos;
    Rgb cor;
    float raio = 12.0f;
    float intensidade = 1.0f;
    float tremor = 0.0f;
    float fase = 0.0f;
    bool poste = false;      // luz de poste (o frontend desenha o cone na chuva)
};

struct Street {
    RectXZ area;             // asfalto inteiro
    RectXZ rolamento;        // pista central (sem estacionamento)
    bool aoLongoDeX = true;  // direção da rua
};

struct Block {
    int ix = 0;
    int iz = 0;
    int distrito = 0;
    RectXZ calcada;          // quarteirão inteiro, incluindo a calçada
    RectXZ interior;         // área dos lotes
};

// [eldoria] Plataforma elevada (terraço): piso físico na altura dada e
// caixa desenhada com a textura do chão.
struct Platform {
    RectXZ area;
    float altura = 0.4f;
    std::string textura = "mossy_cobblestone";
    int distrito = 0;
};

// Resultado do CityGenerator: tudo o que existe na cidade, sem raylib.
class CityLayout {
public:
    uint64_t seed = 0;
    CityConfig config;
    std::vector<District> distritos;
    std::vector<Block> quarteiroes;
    std::vector<Street> ruas;
    std::vector<RectXZ> cruzamentos;
    std::vector<Placement> instancias;
    std::vector<NeonSign> letreiros;
    std::vector<CityLight> luzes;
    AABB limites;
    Vec3 origem;             // canto (x mínimo, z mínimo) da grade
    std::vector<Platform> plataformas;  // [eldoria] terraços (pisos elevados)
    // [eldoria] ponto de chegada fixo (portal-âncora); senão spawnPoint() procura no centro.
    bool temChegada = false;
    Vec3 chegada;
    float yawChegada = 0.0f;

    // Distrito sob um ponto (ruas pertencem ao quarteirão mais próximo).
    const District* districtAt(const Vec3& p) const;
    int districtIndexAt(const Vec3& p) const;
    int districtIndex(const std::string& id) const;

    // Ponto de nascimento do jogador: calçada do centro, livre de colisão.
    Vec3 spawnPoint() const;
    // Ponto andável (calçada ou parque) do distrito, livre de colisão.
    Vec3 randomWalkablePoint(const std::string& distritoId, Random& rng) const;

    // Posição de um save: devolve p se estiver dentro do mapa e livre; fora do mapa ou dentro de
    // um prédio (save de versão antiga, mapa que mudou, arquivo editado) volta ao ponto de partida.
    // Acima do chão (voo/montaria voadora) só confere os limites do mapa.
    Vec3 posicaoSegura(const Vec3& p) const;

    // [eldoria] Ponto livre em volta de uma estrutura do distrito (a `indice`-ésima de `modelo`,
    // em módulo), a `distMin`..`distMax` metros da borda dela. Devolve false se não há a estrutura
    // ou nenhum ponto livre (o chamador então cai no ponto aleatório do distrito).
    bool pointNearModel(const std::string& distritoId, const std::string& modelo, int indice,
                        float distMin, float distMax, Random& rng, Vec3& out) const;

    // true se um círculo de raio r em p não toca nenhum collider.
    bool isFree(const Vec3& p, float raio) const;
    // Caixas de colisão (prédios e props sólidos) para World::addCollider.
    std::vector<AABB> colliders() const;
    AABB bounds() const { return limites; }
    // Registra colliders e limites no mundo.
    void applyTo(World& world) const;

    // Quarteirão que contém o ponto (ou -1).
    int blockAt(const Vec3& p) const;
};

} // namespace warlock
