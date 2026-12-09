#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

struct Attributes {
    int forca = 5;
    int agilidade = 5;
    int intelecto = 5;
    int vigor = 5;
    int tecnologia = 5;
    int magia = 5;

    int total() const { return forca + agilidade + intelecto + vigor + tecnologia + magia; }
};

// Proporções relativas ao corpo humano padrão (1.0). altura em metros.
struct BodyProportions {
    float altura = 1.80f;
    float largura = 1.0f;  // ombros e quadril
    float cabeca = 1.0f;
    float tronco = 1.0f;
    float bracos = 1.0f;
    float pernas = 1.0f;
};

struct RaceDef {
    std::string id;
    std::string nome;
    std::string descricao;
    bool sintetico = false;
    Attributes atributos;
    BodyProportions corpo;
    float vidaBase = 100.0f;
    float energiaBase = 100.0f;
    float velocidade = 4.0f;  // caminhada, m/s
    float forcaPulo = 6.0f;   // velocidade vertical inicial, m/s
    std::string faccaoPadrao;
    std::array<uint8_t, 3> cor{200, 200, 200};
    std::string modelo;       // caminho relativo a assets/ (opcional)
};

struct DerivedStats {
    float vidaMax = 100.0f;
    float energiaMax = 100.0f;
    float velocidade = 4.0f;
    float forcaPulo = 6.0f;
    float raio = 0.35f;
};

// Atributos influenciam os números finais da ficha.
DerivedStats computeStats(const RaceDef& race);

class RaceRegistry {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const RaceDef* find(const std::string& id) const;
    const std::vector<RaceDef>& all() const { return races_; }
    bool empty() const { return races_.empty(); }

private:
    std::vector<RaceDef> races_;
};

} // namespace warlock
