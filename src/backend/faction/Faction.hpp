#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

struct FactionDef {
    std::string id;
    std::string nome;
    std::string descricao;
};

enum class Attitude { Hostil, Neutro, Amigavel };

const char* attitudeName(Attitude a);

// Relações simétricas entre facções, de -100 (guerra) a 100 (aliança).
class FactionSystem {
public:
    static constexpr int kMin = -100;
    static constexpr int kMax = 100;
    static constexpr int kLimiarHostil = -30;
    static constexpr int kLimiarAmigavel = 30;

    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const FactionDef* find(const std::string& id) const;
    const std::vector<FactionDef>& all() const { return factions_; }

    int relation(const std::string& a, const std::string& b) const;
    void setRelation(const std::string& a, const std::string& b, int value);
    void adjustRelation(const std::string& a, const std::string& b, int delta);
    Attitude attitude(const std::string& a, const std::string& b) const;

    Json relationsToJson() const;
    void relationsFromJson(const Json& j);

private:
    static std::pair<std::string, std::string> key(const std::string& a, const std::string& b);

    std::vector<FactionDef> factions_;
    std::map<std::pair<std::string, std::string>, int> relations_;
};

} // namespace warlock
