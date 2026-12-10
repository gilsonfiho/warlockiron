#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

class World;
class FactionSystem;

struct SaveData {
    int versao = 1;
    std::string nomeJogador;
    std::string racaId;
    std::string faccaoId;
    uint64_t seedMundo = 0;
    Vec3 posicao;
    float yaw = 0.0f;
    float vida = 0.0f;
    float energia = 0.0f;
    std::string distritoAtual;
    double tempoJogo = 0.0;
    std::string dataHora;     // ISO 8601, horário local
    Json relacoesFaccoes = Json::array();
    Json extra = Json::object();  // espaço para sistemas futuros (missões, inventário)
};

Json saveToJson(const SaveData& s);
SaveData saveFromJson(const Json& j);

bool writeSave(const std::string& path, const SaveData& s, std::string* err = nullptr);
std::optional<SaveData> readSave(const std::string& path, std::string* err = nullptr);
bool saveExists(const std::string& path);

// Copia o estado do jogador do mundo para o save e vice-versa.
SaveData captureSave(const World& world, const FactionSystem* factions);
// Recria o jogador no mundo a partir do save. O mundo já deve estar gerado
// com o mesmo seed. Retorna o id do jogador.
uint32_t applySave(World& world, const SaveData& s, FactionSystem* factions);

std::string nowIso8601();

} // namespace warlock
