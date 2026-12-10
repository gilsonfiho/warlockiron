#pragma once

#include <cstdint>

#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "core/Random.hpp"

namespace warlock {

// Gera a cidade a partir de um seed e das definições em assets/data.
// Determinístico: o mesmo seed com os mesmos dados gera a mesma cidade.
//
// Layout: grade de quarteirões separados por ruas de asfalto, cada um com
// calçada em volta. Os distritos ocupam faixas oeste -> leste (configuráveis
// em mundo.json) com bordas irregulares; quarteirões na divisa misturam
// props do vizinho para suavizar a transição.
class CityGenerator {
public:
    CityGenerator(uint64_t seed, const CityDefs& defs);

    CityLayout generate();

private:
    struct Lot {
        RectXZ area;
        Vec3 frente;  // direção da rua para onde a fachada olha
    };

    void assignDistricts();
    void buildStreets();
    void fillBlock(Block& b);
    void fillLotsSmall(const Block& b);
    void fillLotsMedium(const Block& b);
    void fillPark(const Block& b);
    void fillSidewalks(const Block& b);
    void scatterLotProps(const Block& b, const District& d, int tentativas);
    void addSkyline();

    // Coloca um prédio no lote, encostado na fachada. Devolve o índice ou -1.
    int placeBuilding(const Lot& lot, const District& d, int distrito);
    void addSigns(const Placement& predio, const Vec3& frente, const District& d, int distrito);

    // Instancia um modelo; devolve o índice em layout_.instancias ou -1.
    int place(const std::string& modelo, PlacementKind tipo, const Vec3& pos, float yaw,
              const Vec3& escalaExtra, int distrito);
    bool overlapsAny(const AABB& box, float margem) const;
    bool fitsInside(const AABB& box, const RectXZ& r) const;
    const std::string* pick(const std::vector<WeightedId>& lista);
    int neighborDistrict(const Block& b, int lado) const;

    const CityDefs& defs_;
    Random rng_;
    CityLayout layout_;
    std::vector<int> colunaDistrito_;  // por quarteirão
    size_t blocoInicio_ = 0;           // primeira instância do quarteirão atual
};

// Atalho: CityGenerator(seed, defs).generate().
CityLayout generateCity(uint64_t seed, const CityDefs& defs);

} // namespace warlock
