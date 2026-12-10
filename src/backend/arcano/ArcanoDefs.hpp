#pragma once

#include <map>
#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "data/Json.hpp"

namespace warlock {

// Parâmetros arcanos de um distrito (assets/data/arcano.json -> "distritos").
struct ArcanoDistrict {
    // Círculos de runas no chão.
    float cruzamentoChance = 0.4f;   // chance por cruzamento de ruas
    int pracas = 0;                  // círculos grandes em pátios/parques do distrito
    float raioMin = 2.6f;
    float raioMax = 4.0f;
    // Glifos holográficos.
    float glifosLetreiro = 0.5f;     // chance por letreiro neon
    float glifosFachada = 0.1f;      // chance por prédio
    // Cristais flutuantes e portais.
    float cristaisPorQuarteirao = 0.4f;
    float cristalAlturaMin = 1.8f;
    float cristalAlturaMax = 3.8f;
    int portais = 1;
    // Partículas.
    float vagalumes = 0.0f;          // 0..1: densidade de vagalumes mágicos
    float poeira = 0.5f;             // 0..1: poeira brilhante perto de cristais/portais
    std::vector<Rgb> paleta;         // roxo, dourado, ciano...
};

// Aura em volta de NPCs de magia.
struct AuraDefs {
    std::map<std::string, Rgb> racas;  // raça -> cor da aura (sem "aura" no npcs.json)
    Rgb corPadrao{150, 90, 255};       // quando o NPC tem "aura": "arcana"
    float raio = 0.9f;                 // m
    float intensidade = 1.0f;
    float distanciaMax = 38.0f;        // só gera partículas perto da câmera
};

// Aurora mágica no céu.
struct AuroraDefs {
    bool ativa = true;
    float intensidade = 0.55f;
    float velocidade = 0.18f;
    float douradoHorizonte = 0.35f;  // faixa dourada tênue no horizonte
    std::vector<Rgb> cores;
};

// Efeito ao abrir um diálogo.
struct InteracaoArcanaDefs {
    float raio = 2.4f;
    float duracaoSurto = 1.6f;
    int particulas = 70;
    float fadeSaida = 0.9f;
    Rgb cor{176, 123, 255};
    Rgb cor2{255, 201, 74};
};

struct ArcanoPerformance {
    float distRunas = 75.0f;
    float distGlifos = 70.0f;
    float distCristais = 85.0f;
    float distPortais = 130.0f;
    int maxLuzes = 5;           // luzes dinâmicas arcanas por frame
    int maxParticulas = 1400;   // tamanho do pool
};

struct ArcanoDefs {
    bool ativo = true;
    uint64_t seedExtra = 0x41524341;
    std::map<std::string, Rgb> cores;  // nomes -> cores ("roxo", "dourado", "ciano"...)
    std::map<std::string, ArcanoDistrict> distritos;
    AuraDefs aura;
    AuroraDefs aurora;
    InteracaoArcanaDefs interacao;
    ArcanoPerformance desempenho;
    int glifosNoAtlas = 32;

    const ArcanoDistrict* find(const std::string& distritoId) const;

    // Decide se um NPC tem aura. `campoAura` é o texto de "aura" no npcs.json:
    // "arcana" liga com a cor padrão, "nenhuma" desliga, vazio usa a raça
    // (aura.racas). Devolve true e a cor quando houver aura.
    bool auraFor(const std::string& racaId, const std::string& campoAura, Rgb& cor) const;

    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
};

} // namespace warlock
