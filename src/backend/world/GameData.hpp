#pragma once

#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "combat/CombatDefs.hpp"
#include "faction/Faction.hpp"
#include "item/Item.hpp"
#include "progression/Progression.hpp"
#include "race/Race.hpp"

namespace warlock {

// Todo o conteúdo carregado de assets/data. Novos sistemas (distritos, NPCs,
// diálogos) acrescentam seus registros aqui.
struct GameData {
    std::string assetsDir;
    RaceRegistry racas;
    FactionSystem faccoes;
    ProgressionDef progressao;  // progressao.json: nível e XP
    CityDefs cidade;  // distritos.json, modelos_cidade.json e mundo.json
    ItemRegistry itens;  // itens.json (itens e configuração do inventário)
    CombatDefs combate;  // combate.json: armas, regras e IA hostil

    // Carrega tudo de <assetsDir>/data. Erros não fatais vão para warnings.
    bool loadAll(const std::string& assetsDirPath, std::vector<std::string>* errors = nullptr);
    std::string dataPath(const std::string& file) const { return assetsDir + "/data/" + file; }
};

} // namespace warlock
