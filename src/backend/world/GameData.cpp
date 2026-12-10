#include "world/GameData.hpp"

namespace warlock {

bool GameData::loadAll(const std::string& assetsDirPath, std::vector<std::string>* errors) {
    assetsDir = assetsDirPath;
    bool ok = true;
    std::string err;
    if (!racas.loadFromFile(dataPath("racas.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!faccoes.loadFromFile(dataPath("faccoes.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    return ok;
}

} // namespace warlock
