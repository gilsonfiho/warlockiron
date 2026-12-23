#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

class CityLayout;

// [areas] Área restrita de areas.json: um círculo da cidade fechado por uma barreira que só
// deixa passar quem tem a flag de acesso (escolha do Ato II, #87).
struct AreaDef {
    std::string id;
    std::string nome;
    std::string mundo = "nexo";
    std::string distrito;
    float raio = 6.0f;
    int cor[3] = {120, 200, 255};
    std::vector<std::string> aparece;  // flags que fazem a área existir (vazio = sempre)
    std::string acesso;                // flag que abre a barreira
    std::string negado;                // aviso para quem esbarra nela fechada
    float vidaPorSegundo = 0.0f;       // descanso de quem está dentro
    float energiaPorSegundo = 0.0f;

    bool visible(const std::set<std::string>& flags) const;
    bool open(const std::set<std::string>& flags) const { return flags.count(acesso) > 0; }
};

class AreaDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    const AreaDef* find(const std::string& id) const;
    const std::vector<AreaDef>& all() const { return areas_; }

private:
    std::vector<AreaDef> areas_;
};

// Uma área colocada no mapa.
struct AreaSite {
    const AreaDef* def = nullptr;
    Vec3 pos;
    float raio = 0.0f;  // pode ser menor que o do dado se o distrito não tiver espaço

    bool contains(const Vec3& p, float folga = 0.0f) const { return distanceXZ(p, pos) < raio + folga; }
};

// Círculo que a área não pode cobrir (portal, NPC, ponto de partida).
struct AreaAvoid {
    Vec3 pos;
    float raio = 0.0f;
};

// Escolhe o lugar da área: dentro de um quarteirão do distrito, sem tocar em prédio nem em
// `evitar`, e com caminho livre até a calçada. Mesma cidade e mesmos desvios = mesmo lugar.
// false se o distrito não tem espaço nem para metade do raio.
bool placeArea(const CityLayout& cidade, const AreaDef& def, const std::vector<AreaAvoid>& evitar, AreaSite& out);

// Leva `p` para fora da barreira. false se já estava fora.
bool pushOutOfArea(const AreaSite& area, float raioCorpo, Vec3& p);

} // namespace warlock
