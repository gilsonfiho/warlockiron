#include "save/SaveGame.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>

#include "faction/Faction.hpp"
#include "world/World.hpp"

namespace warlock {

Json saveToJson(const SaveData& s) {
    Json j{
        {"versao", kSaveVersao},
        {"jogador", {{"nome", s.nomeJogador}, {"raca", s.racaId}, {"faccao", s.faccaoId}}},
        {"mundo", {{"seed", s.seedMundo}, {"distrito", s.distritoAtual}, {"tempo", s.tempoJogo}}},
        {"posicao", writeVec3(s.posicao)},
        {"yaw", s.yaw},
        {"vida", s.vida},
        {"energia", s.energia},
        {"data_hora", s.dataHora},
        {"relacoes", s.relacoesFaccoes},
        {"extra", s.extra},
    };
    if (!s.inventario.is_null()) j["inventario"] = s.inventario;
    return j;
}

SaveData saveFromJson(const Json& j) {
    SaveData s;
    s.versao = j.value("versao", 1);
    const Json& p = j.at("jogador");
    s.nomeJogador = p.value("nome", "");
    s.racaId = p.value("raca", "");
    s.faccaoId = p.value("faccao", "");
    const Json& m = j.at("mundo");
    s.seedMundo = m.value("seed", static_cast<uint64_t>(0));
    s.distritoAtual = m.value("distrito", "");
    s.tempoJogo = m.value("tempo", 0.0);
    s.posicao = readVec3(j.value("posicao", Json::array()));
    s.yaw = j.value("yaw", 0.0f);
    s.vida = j.value("vida", 0.0f);
    s.energia = j.value("energia", 0.0f);
    s.dataHora = j.value("data_hora", "");
    s.relacoesFaccoes = j.value("relacoes", Json::array());
    s.extra = j.value("extra", Json::object());
    // Saves da versão 1 não têm inventário: fica nulo e o jogo entrega o kit inicial.
    if (j.contains("inventario") && j["inventario"].is_object()) s.inventario = j["inventario"];
    return s;
}

bool writeSave(const std::string& path, const SaveData& s, std::string* err) {
    return saveJsonFile(path, saveToJson(s), err);
}

std::optional<SaveData> readSave(const std::string& path, std::string* err) {
    Json j;
    if (!loadJsonFile(path, j, err)) return std::nullopt;
    try {
        return saveFromJson(j);
    } catch (const std::exception& e) {
        if (err) *err = std::string("save corrompido: ") + e.what();
        return std::nullopt;
    }
}

bool saveExists(const std::string& path) {
    std::error_code ec;
#if defined(__cpp_char8_t)
    return std::filesystem::exists(std::filesystem::path(std::u8string(path.begin(), path.end())), ec);
#else
    return std::filesystem::exists(std::filesystem::u8path(path), ec);
#endif
}

SaveData captureSave(const World& world, const FactionSystem* factions) {
    SaveData s;
    s.seedMundo = world.seed();
    s.tempoJogo = world.tempo();
    s.dataHora = nowIso8601();
    if (const Entity* p = world.player()) {
        s.nomeJogador = p->nome;
        s.racaId = p->racaId;
        s.faccaoId = p->faccaoId;
        s.posicao = p->pos;
        s.yaw = p->yaw;
        s.vida = p->stats.vida;
        s.energia = p->stats.energia;
    }
    if (factions) s.relacoesFaccoes = factions->relationsToJson();
    return s;
}

uint32_t applySave(World& world, const SaveData& s, FactionSystem* factions) {
    if (const Entity* old = world.player()) world.remove(old->id);
    const EntityId id = world.spawnCharacter(s.nomeJogador, s.racaId, EntityKind::Player,
                                             s.posicao, s.yaw, s.faccaoId);
    if (Entity* p = world.get(id)) {
        if (s.vida > 0.0f) p->stats.vida = std::min(s.vida, p->stats.vidaMax);
        p->stats.energia = std::min(s.energia, p->stats.energiaMax);
    }
    if (factions && s.relacoesFaccoes.is_array()) factions->relationsFromJson(s.relacoesFaccoes);
    return id;
}

std::string nowIso8601() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tm);
    return buf;
}

} // namespace warlock
