#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

// Cor RGB de 8 bits (lida de "#rrggbb" nos JSON).
struct Rgb {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
};

// Aceita "#rrggbb" ou "rrggbb". Devolve false se o texto for inválido.
bool parseHexColor(const std::string& text, Rgb& out);

// Um modelo do catálogo (assets/data/modelos_cidade.json).
// [#167] Roda de um veículo: malhas próprias do .glb (tools/modelos/separar_rodas.py)
// que giram em volta do eixo X passando por `centro` (unidades do arquivo).
struct WheelDef {
    Vec3 centro;
    float raio = 0.3f;
    std::vector<int> malhas;
    bool esterca = false;  // roda da frente: acompanha o volante
};

struct ModelDef {
    std::string id;
    std::string arquivo;      // relativo a assets/models
    std::string categoria;    // predio, carro, poste, prop, industrial, arvore, planta, pedra
    float escala = 1.0f;      // unidades do arquivo -> metros
    Vec3 min;                 // caixa do .glb em unidades do arquivo
    Vec3 max;
    bool colisao = true;
    bool temCaixaColisao = false;
    Vec3 colisaoMin;          // caixa de colisão própria (unidades do arquivo)
    Vec3 colisaoMax;
    // [#128] Telhado medido na malha (tools/modelos/medir_telhados.py): caixas
    // {x0, z0, x1, z1, topo} em unidades do arquivo. Vazio = usa a caixa inteira.
    std::vector<std::array<float, 5>> telhado;
    float frenteYaw = 0.0f;   // radianos: gira o modelo para a fachada olhar para +Z
    std::vector<Vec3> luzes;  // pontos de luz (unidades do arquivo)
    std::vector<int> vidro;   // [motorista] malhas do .glb que são vidro (translúcidas com gente dentro)
    // [farol] Onde ficam as luzes do veículo: malhas do .glb que são farol e lanterna ou,
    // num modelo de malha única (moto), o ponto de cada uma (unidades do arquivo).
    std::vector<int> farois;
    std::vector<int> lanternas;
    std::vector<Vec3> farolPonto;     // vazio ou um ponto
    std::vector<Vec3> lanternaPonto;
    std::vector<WheelDef> rodas;      // [#167] vazio = rodas fundidas ou sem rodas

    Vec3 tamanho(float escalaExtra = 1.0f) const { return (max - min) * (escala * escalaExtra); }
};

struct WeightedId {
    std::string id;
    float peso = 1.0f;
};

struct SignDefs {
    float chance = 0.8f;
    int maxPorPredio = 1;
    float alturaMin = 3.0f;
    float alturaMax = 10.0f;
    std::vector<std::string> textos;
};

enum class LotStyle { Pequenos, Medios, Parque };

// Distrito: identidade visual e regras de geração. Todo o texto vem do JSON.
struct District {
    std::string id;
    std::string nome;
    std::string descricao;
    std::vector<Rgb> neon;
    Rgb luzRua{255, 200, 150};
    Rgb vegetacao{255, 255, 255};
    std::string texQuarteirao = "square_concrete_pavers";
    std::string texCalcada = "square_concrete_pavers";
    LotStyle lotes = LotStyle::Pequenos;
    float densidade = 0.9f;
    float alturaMin = 6.0f;
    float alturaMax = 40.0f;
    std::vector<WeightedId> predios;
    std::string poste;
    float espacoPostes = 16.0f;
    bool semaforos = false;
    bool faixasPedestre = false;
    std::vector<WeightedId> propsCalcada;
    float densidadePropsCalcada = 0.5f;
    std::vector<WeightedId> propsLote;
    float densidadePropsLote = 0.5f;
    std::vector<WeightedId> arvores;
    std::vector<WeightedId> carros;
    float chanceCarro = 0.3f;
    SignDefs letreiros;
};

// [eldoria] Lua no céu: direção em graus (azimute a partir de +Z, girando
// para +X; elevação acima do horizonte), diâmetro em pixels a 900 px de altura.
struct MoonDef {
    float azimute = 0.0f;
    float elevacao = 30.0f;
    float tamanho = 40.0f;
    Rgb cor{240, 240, 230};
};

// Ambiente visual (lido pelo frontend, mas é dado puro).
struct AmbienceDefs {
    Rgb ceuTopo{4, 3, 13};
    Rgb ceuHorizonte{27, 22, 56};
    Rgb nevoa{26, 23, 51};
    float densidadeNevoa = 0.0115f;
    Rgb luzAmbiente{58, 74, 122};
    float intensidadeAmbiente = 0.55f;
    Rgb luzLua{143, 168, 255};
    float intensidadeLua = 0.25f;
    float chuva = 1.0f;
    float molhado = 0.8f;
    // [eldoria] céu e chão por mundo
    std::string texturaChao = "asphalt_02";  // plano que cobre o mapa todo
    Rgb brilhoNuvens{70, 30, 90};            // luz da cidade refletida nas nuvens baixas
    int brilhoNuvensAlfa = 110;
    int estrelas = 0;                        // [eldoria] estrelas no céu (0 = nenhuma)
    std::vector<MoonDef> luas;
};

// Lê "ambiente" (mundo.json ou mundos.json) por cima dos valores de `base`.
AmbienceDefs parseAmbience(const Json& a, const AmbienceDefs& base = {});

// Parâmetros da grade da cidade (assets/data/mundo.json).
struct CityConfig {
    uint64_t seed = 1337;
    int quarteiroesX = 7;
    int quarteiroesZ = 7;
    float tamanhoQuarteirao = 48.0f;  // distância entre eixos de rua
    float larguraRua = 12.0f;
    float larguraCalcada = 4.0f;
    float alturaCalcada = 0.15f;
    float faixaEstacionamento = 2.5f;
    std::vector<std::string> regioes{"zona_industrial", "centro_neon", "bosque_sintetico"};
    std::vector<float> fracoes{0.3f, 0.4f, 0.3f};
    float chanceBordaIrregular = 0.35f;
    bool anelHorizonte = true;
    bool meioFio = true;     // [eldoria] false = sem degrau de calçada (mundo aberto)
    AmbienceDefs ambiente;
};

// Tudo o que a cidade precisa dos JSON.
struct CityDefs {
    std::vector<District> distritos;
    std::map<std::string, ModelDef> modelos;
    CityConfig mundo;

    const District* findDistrict(const std::string& id) const;
    const ModelDef* findModel(const std::string& id) const;

    bool loadDistricts(const std::string& path, std::string* err = nullptr);
    bool loadModels(const std::string& path, std::string* err = nullptr);
    bool loadWorld(const std::string& path, std::string* err = nullptr);
    bool loadDistrictsJson(const Json& root, std::string* err = nullptr);
    bool loadModelsJson(const Json& root, std::string* err = nullptr);
    bool loadWorldJson(const Json& root, std::string* err = nullptr);
};

} // namespace warlock
