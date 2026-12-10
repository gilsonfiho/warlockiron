#include "faction/Faction.hpp"

#include <algorithm>

namespace warlock {

const char* attitudeName(Attitude a) {
    switch (a) {
    case Attitude::Hostil: return "hostil";
    case Attitude::Amigavel: return "amigável";
    default: return "neutro";
    }
}

std::pair<std::string, std::string> FactionSystem::key(const std::string& a, const std::string& b) {
    return a < b ? std::make_pair(a, b) : std::make_pair(b, a);
}

bool FactionSystem::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool FactionSystem::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<FactionDef> list;
        for (const Json& j : root.at("faccoes")) {
            FactionDef f;
            f.id = j.at("id").get<std::string>();
            f.nome = j.value("nome", f.id);
            f.descricao = j.value("descricao", "");
            list.push_back(std::move(f));
        }
        factions_ = std::move(list);
        relations_.clear();
        if (root.contains("relacoes")) relationsFromJson(root["relacoes"]);
    } catch (const std::exception& e) {
        if (err) *err = std::string("faccoes.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const FactionDef* FactionSystem::find(const std::string& id) const {
    for (const auto& f : factions_) {
        if (f.id == id) return &f;
    }
    return nullptr;
}

int FactionSystem::relation(const std::string& a, const std::string& b) const {
    if (a == b) return kMax;
    const auto it = relations_.find(key(a, b));
    return it == relations_.end() ? 0 : it->second;
}

void FactionSystem::setRelation(const std::string& a, const std::string& b, int value) {
    if (a == b) return;
    relations_[key(a, b)] = std::clamp(value, kMin, kMax);
}

void FactionSystem::adjustRelation(const std::string& a, const std::string& b, int delta) {
    setRelation(a, b, relation(a, b) + delta);
}

Attitude FactionSystem::attitude(const std::string& a, const std::string& b) const {
    const int r = relation(a, b);
    if (r <= kLimiarHostil) return Attitude::Hostil;
    if (r >= kLimiarAmigavel) return Attitude::Amigavel;
    return Attitude::Neutro;
}

Json FactionSystem::relationsToJson() const {
    Json arr = Json::array();
    for (const auto& [k, v] : relations_) {
        arr.push_back({{"a", k.first}, {"b", k.second}, {"valor", v}});
    }
    return arr;
}

void FactionSystem::relationsFromJson(const Json& j) {
    for (const Json& r : j) {
        setRelation(r.at("a").get<std::string>(), r.at("b").get<std::string>(),
                    r.at("valor").get<int>());
    }
}

} // namespace warlock
