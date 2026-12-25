#pragma once

#include <array>
#include <cstdint>
#include <map>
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

// Acesso a um atributo pelo nome ("forca", "agilidade", ...). nullptr se inválido.
int* attributeByName(Attributes& a, const std::string& nome);
int attributeValue(const Attributes& a, const std::string& nome);
const std::vector<std::string>& attributeNames();

// Proporções relativas ao corpo humano padrão (1.0). altura em metros.
struct BodyProportions {
    float altura = 1.80f;
    float largura = 1.0f;  // ombros e quadril
    float cabeca = 1.0f;
    float tronco = 1.0f;
    float bracos = 1.0f;
    float pernas = 1.0f;
};

// Nomes das animações do modelo da raça (procuradas pelo nome no .glb).
struct RaceAnimNames {
    std::string parado;
    std::string andar;
    std::string correr;
    std::string pular;        // laço no ar
    std::string pularInicio;  // opcional: impulso, tocado uma vez ao sair do chão
    std::string atacar;       // [combate] golpe corpo a corpo (uma vez)
    std::string dano;         // [combate] reação ao ser atingido (uma vez)
    std::string morrer;       // [combate] queda (para no último quadro)
    std::string pastar;       // [fauna] opcional: cabeça baixa comendo (animal parado e calmo)
};

// [combate] Valores de luta da raça (bloco "combate" em racas.json).
struct RaceCombat {
    std::string arma = "punhos";               // arma padrão (id em combate.json)
    float dano = 1.0f;                         // multiplicador do dano causado
    std::map<std::string, float> resistencias; // tipo de dano -> fração reduzida (negativo = fraqueza)

    float resistencia(const std::string& tipo) const;
};

// Como o frontend desenha a raça. Só dados: o backend não desenha nada.
struct RaceVisual {
    float escala = 1.0f;     // multiplicador sobre a altura normalizada (corpo.altura)
    float largura = 1.0f;    // multiplicador extra em X/Z, além de corpo.largura
    bool temTinta = false;
    std::array<uint8_t, 3> tinta{255, 255, 255};  // multiplica a cor do material
    bool holografico = false;
    RaceAnimNames anim;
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
    RaceVisual visual;
    RaceCombat combate;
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
