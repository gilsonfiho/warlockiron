#pragma once

#include <array>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "mob/Mob.hpp"

namespace warlock {

// [fendas] Definições dos eventos de fenda (assets/data/eventos.json): de tempos
// em tempos um portal instável se abre e uma onda de mobs do outro mundo
// atravessa. Só dados e regras, sem raylib.
struct RiftRules {
    float primeiraEspera = 150.0f;   // s depois de entrar no mundo até o primeiro sorteio
    float intervaloMin = 240.0f;     // s entre sorteios
    float intervaloMax = 480.0f;
    float chance = 0.75f;            // probabilidade de o sorteio abrir de fato uma fenda
    float duracao = 180.0f;          // s até a fenda se fechar sozinha (sem recompensa)
    float raioOnda = 8.0f;           // m em volta do portal onde a onda aparece
    float distanciaMinJogador = 25.0f;
    float distanciaMaxJogador = 0.0f;  // 0 = sem limite
    int maxSimultaneas = 1;
    float preferenciaInstavel = 0.85f;  // chance de escolher um portal instável (#46) quando há algum
};

struct RiftTexts {
    std::string aviso = "Uma fenda se abriu em {distrito}";
    std::string avisoDetalhe;
    std::string guardiao;
    std::string fechada;
    std::string fechadaDetalhe;
    std::string expirou;
    std::string expirouDetalhe;
    std::string hudTitulo = "FENDA ABERTA";
    std::string hudRestantes = "{n} restantes";
    std::string hudGuardiao;
    std::string origemArcano = "arcanas";
    std::string origemTecnologico = "tecnológicas";
    std::string origemHibrido = "híbridas";
};

struct RiftWaveEntry {
    std::string mob;
    int min = 1;
    int max = 1;
};

struct RiftReward {
    int xp = 0;
    std::string drops;  // tabela em drops.json
};

struct RiftDef {
    std::string id;
    std::string nome;
    std::string mundo = "nexo";           // mundo onde a fenda abre (mundos.json)
    MobOrigin origem = MobOrigin::Arcano;
    std::array<uint8_t, 3> cor{170, 110, 255};
    float peso = 1.0f;
    std::vector<RiftWaveEntry> onda;
    std::string guardiao;                 // mob chefe (vazio = sem guardião)
    float chanceGuardiao = 0.0f;
    RiftReward recompensa;
};

class RiftDatabase {
public:
    bool loadFromFile(const std::string& path, const MobDatabase& mobs, std::string* err = nullptr);
    bool loadFromJson(const Json& root, const MobDatabase& mobs, std::string* err = nullptr);

    const RiftRules& regras() const { return regras_; }
    const RiftTexts& textos() const { return textos_; }
    const std::vector<RiftDef>& all() const { return fendas_; }
    const RiftDef* find(const std::string& id) const;
    size_t size() const { return fendas_.size(); }

    // Texto da origem na tela ("arcanas"...).
    const std::string& origemTexto(MobOrigin o) const;

private:
    RiftRules regras_;
    RiftTexts textos_;
    std::vector<RiftDef> fendas_;
};

// Troca {chave} por valor no texto ({distrito}, {n}, {origem}...).
std::string riftFormat(std::string texto, const std::string& chave, const std::string& valor);

} // namespace warlock
