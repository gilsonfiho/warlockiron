#pragma once

#include <set>
#include <string>
#include <vector>

#include "city/CityLayout.hpp"
#include "item/Item.hpp"

namespace warlock {

// [coletaveis] Itens escondidos pelo mapa (coletaveis.json, issue #179). Cada ponto dá um item uma
// única vez por personagem. O lugar sai de uma regra (distrito, telhado ou objeto, altura), não de
// uma coordenada: assim o item continua num lugar alcançável em qualquer cidade.
enum class CollectibleSpot {
    Telhado,  // em cima de um prédio: chega-se com montaria voadora
    Objeto,   // em cima de um objeto baixo da rua: chega-se pulando
};

struct CollectibleDef {
    std::string id;  // vai no save: não mudar depois de publicado
    std::string mundo = "nexo";
    std::string distrito;
    CollectibleSpot onde = CollectibleSpot::Telhado;
    std::vector<std::string> modelos;  // só em cima destes (vazio = qualquer um)
    float alturaMin = 0.0f;            // m, altura do topo
    float alturaMax = 60.0f;
    float distanciaMax = 0.0f;         // m até o ponto de partida (0 = sem limite)
    std::vector<std::string> itens;    // ganha o primeiro que a raça do jogador pode usar
};

class CollectibleDatabase {
public:
    bool loadFromJson(const Json& root, const ItemRegistry& itens, std::string* err = nullptr);
    const std::vector<CollectibleDef>& all() const { return defs_; }
    const CollectibleDef* find(const std::string& id) const;
    float feixe() const { return feixe_; }      // m: altura da coluna de luz que denuncia o item
    float revelar() const { return revelar_; }  // m: distância em que ele aparece no mapa e no minimapa

private:
    std::vector<CollectibleDef> defs_;
    float feixe_ = 14.0f;
    float revelar_ = 45.0f;
};

struct CollectibleSite {
    const CollectibleDef* def = nullptr;
    Vec3 pos;
};

// Lugar de cada coletável do mundo, espalhados o mais longe possível uns dos outros e do ponto de
// partida. Mesma cidade e mesmos dados = mesmos lugares, com ou sem itens já pegos.
std::vector<CollectibleSite> placeCollectibles(const CollectibleDatabase& db, const std::string& mundo,
                                               const CityLayout& cidade, std::vector<std::string>* avisos = nullptr);

// Item do ponto para a raça: o primeiro da lista que ela pode usar (senão, o primeiro).
const ItemDef* collectibleItem(const CollectibleDef& def, const ItemRegistry& itens, const std::string& racaId);

// Save: extra["coletaveis"], lista dos ids já pegos. Save antigo ou bloco inválido: nenhum.
Json collectedToJson(const std::set<std::string>& pegos);
std::set<std::string> collectedFromJson(const Json& j);

} // namespace warlock
