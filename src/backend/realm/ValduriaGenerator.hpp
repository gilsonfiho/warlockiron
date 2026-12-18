#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "arcano/ArcanoLayout.hpp"
#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "data/Json.hpp"

namespace warlock {

// [valduria] Gerador do mundo arcano (assets/data/valduria.json). Não usa a
// grade de ruas da cidade: o mapa é uma grade de células (vista de cima em
// texto) em que cada letra é uma região. O resultado é um CityLayout (as
// regiões viram distritos), então colisão, piso, minimapa, NPCs e mobs usam o
// mesmo caminho da cidade.

struct ValduriaStructure {
    std::string modelo;
    int minimo = 1;
    int maximo = 1;
    float escala = 1.0f;
    bool centro = false;      // no centro da região (no terraço mais alto, se houver)
    float anelMin = 0.0f;     // > 0: em volta do portal-âncora, nesta distância (m)
    float anelMax = 0.0f;
};

struct ValduriaLights {
    Rgb cor{255, 180, 110};
    float raio = 12.0f;
    float intensidade = 1.2f;
    float chance = 0.0f;      // por estrutura
};

struct ValduriaTerraces {
    int niveis = 0;
    float altura = 0.45f;     // degrau entre níveis (m)
    float recuo = 12.0f;      // quanto cada nível encolhe de cada lado (m)
    std::string textura = "mossy_cobblestone";
};

struct ValduriaRegion {
    std::string distrito;
    float arvores = 0.5f;     // por 100 m²
    float plantas = 1.0f;
    float pedras = 0.2f;
    std::vector<WeightedId> plantasLista;
    std::vector<WeightedId> pedrasLista;
    std::vector<WeightedId> props;
    int propsPorEstrutura = 0;
    std::vector<ValduriaStructure> estruturas;
    ValduriaLights luzes;
    ValduriaTerraces terracos;
};

struct ValduriaAnchor {
    std::string distrito;
    float yaw = 0.0f;         // radianos
    float raio = 2.0f;
    Rgb corA{155, 107, 255};
    Rgb corB{255, 210, 122};
    float clareira = 14.0f;   // nada sólido nasce a menos disso do portal
};

struct ValduriaHorizon {
    std::vector<WeightedId> modelos;
    float distMin = 40.0f, distMax = 95.0f;
    float espacoMin = 34.0f, espacoMax = 52.0f;
    float escalaMin = 0.9f, escalaMax = 1.5f;
    int aneis = 2;
};

struct ValduriaDefs {
    uint64_t seed = 3412;
    float tamanhoCelula = 36.0f;
    float alturaChao = 0.02f;
    float larguraBorda = 4.0f;
    std::vector<std::string> mapa;          // linhas de cima (norte, +Z) para baixo
    std::map<char, std::string> legenda;    // letra -> id do distrito
    std::vector<ValduriaRegion> regioes;
    ValduriaAnchor ancora;
    ValduriaHorizon horizonte;
    CityDefs cidade;    // distritos de Valdúria + catálogo (cidade + extras) + grade
    Json arcano;        // arcano.json com distritos/céu trocados pelos de Valdúria

    // `base` = definições da cidade (catálogo de modelos e ambiente padrão).
    // `arcanoBase` = arcano.json (cores, auras, desempenho).
    bool loadFromJson(const Json& root, const CityDefs& base, const Json& arcanoBase, std::string* err = nullptr);
    bool loadFromFile(const std::string& path, const CityDefs& base, const Json& arcanoBase,
                      std::string* err = nullptr);
    const ValduriaRegion* region(const std::string& distrito) const;
};

struct ValduriaWorld {
    CityLayout layout;
    Portal ancora;      // portal de chegada e de volta
};

// Mesmo seed + mesmos dados = mesmo mapa.
ValduriaWorld generateValduria(uint64_t seed, const ValduriaDefs& defs);

} // namespace warlock
