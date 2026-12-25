#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"
#include "progression/Progression.hpp"

namespace warlock {

class World;
class FactionSystem;

// Versão do formato do save. 1 = base; 2 = nível e XP; 3 = bloco "inventario";
// 4 = [eldoria] extra["mundos"] (mundo atual, retorno, portais e mundos
// visitados; ver RealmTravel). Saves antigos continuam abrindo: o que faltar
// volta ao padrão (sem extra["mundos"] = começa no Nexo). Em v4, seedMundo é
// sempre o seed da cidade, e posicao é a posição no mundo atual.
// 5 = [portais] extra["mundos"]["portais"] guarda os portais descobertos (por
// proximidade ou travessia) e vale para a viagem rápida; o estado de cada
// portal é refeito do seed (portais.json), não vai no save. Saves v4 abrem:
// só os portais já atravessados contam como descobertos.
// 6 = [campanha] extra["campanha"] (ato atual, atos concluídos e finais vistos; as
// flags de história seguem em extra["flags"]). Saves v5 e anteriores abrem no Ato I.
// 7 = [classes] jogador["classe"] e jogador["classe_escolhida"] (#143). Saves v6 e anteriores
// recebem a classe padrão da raça com classe_escolhida = false, para o jogo poder oferecer a escolha.
constexpr int kSaveVersao = 7;

struct SaveData {
    int versao = kSaveVersao;
    std::string nomeJogador;
    std::string racaId;
    std::string classeId;
    bool classeEscolhida = false;
    std::string faccaoId;
    uint64_t seedMundo = 0;
    Vec3 posicao;
    float yaw = 0.0f;
    float vida = 0.0f;
    float energia = 0.0f;
    std::string distritoAtual;
    double tempoJogo = 0.0;
    std::string dataHora;     // ISO 8601, horário local
    Progress progresso;
    std::vector<std::string> descobertas;  // distritos/locais que já deram XP de descoberta
    Json relacoesFaccoes = Json::array();
    Json inventario;              // Inventory::toJson(); nulo em saves das versões 1 e 2
    Json extra = Json::object();  // espaço para sistemas futuros (missões)
};

Json saveToJson(const SaveData& s);
SaveData saveFromJson(const Json& j);

// Migração de saves antigos: nome, raça, classe ou seed ausentes/inválidos voltam ao padrão
// (Viajante, humano, classe padrão da raça, seed da cidade) em vez de impedir o Continuar. true se mudou algo.
struct GameData;
bool normalizeSave(SaveData& s, const GameData& data);

// [classes] #146: save normalizado cujo personagem ainda está na classe padrão e tem classes para escolher.
bool precisaEscolherClasse(const SaveData& s, const GameData& data);
// Grava a escolha no save. false (sem mudar nada) se a classe não existir ou não for da raça.
bool escolherClasse(SaveData& s, const GameData& data, const std::string& classeId);

bool writeSave(const std::string& path, const SaveData& s, std::string* err = nullptr);
std::optional<SaveData> readSave(const std::string& path, std::string* err = nullptr);
bool saveExists(const std::string& path);

// Copia o estado do jogador do mundo para o save e vice-versa.
SaveData captureSave(const World& world, const FactionSystem* factions);
// Recria o jogador no mundo a partir do save. O mundo já deve estar gerado
// com o mesmo seed. Retorna o id do jogador.
uint32_t applySave(World& world, const SaveData& s, FactionSystem* factions);

// Aplica nível/XP do save na entidade e recalcula a ficha (vida/energia cheias;
// o chamador repõe os valores salvos depois).
struct Entity;
void restoreProgress(Entity& e, const Progress& prog, const GameData* data);

std::string nowIso8601();

} // namespace warlock
