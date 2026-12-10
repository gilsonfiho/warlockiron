#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

class World;
class FactionSystem;

// Versão do formato do save. 1 = sem inventário; 2 = bloco "inventario".
constexpr int kSaveVersao = 2;

struct SaveData {
    int versao = kSaveVersao;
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
    Json inventario;              // Inventory::toJson(); nulo em saves da versão 1
    Json extra = Json::object();  // espaço para sistemas futuros (missões)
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
