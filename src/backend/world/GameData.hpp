#pragma once

#include <string>
#include <vector>

#include "faction/Faction.hpp"
#include "race/Race.hpp"

namespace warlock {

// Todo o conteúdo carregado de assets/data. Novos sistemas (distritos, NPCs,
// diálogos) acrescentam seus registros aqui.
struct GameData {
    std::string assetsDir;
    RaceRegistry racas;
    FactionSystem faccoes;

    // Carrega tudo de <assetsDir>/data. Erros não fatais vão para warnings.
    bool loadAll(const std::string& assetsDirPath, std::vector<std::string>* errors = nullptr);
    std::string dataPath(const std::string& file) const { return assetsDir + "/data/" + file; }
};

} // namespace warlock
