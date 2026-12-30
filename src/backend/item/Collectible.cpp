#include "item/Collectible.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

#include "world/World.hpp"

namespace warlock {

namespace {

constexpr float kFolga = 0.9f;          // m planos em volta do item: cabe o jogador (e a montaria pousa)
constexpr float kDesnivel = 0.35f;      // m tolerados dentro dessa folga (o degrau que se desce andando)
constexpr float kPuloMax = 1.3f;        // m acima do chão que qualquer raça alcança pulando
constexpr float kPassoTelhado = 1.0f;   // m entre os pontos testados num telhado

bool toca(const Vec3& p, float raio, const AABB& c) {
    const float dx = p.x - std::clamp(p.x, c.min.x, c.max.x);
    const float dz = p.z - std::clamp(p.z, c.min.z, c.max.z);
    return dx * dx + dz * dz < raio * raio;
}

float topoEm(const std::vector<AABB>& caixas, const Vec3& p) {
    float h = -1.0f;
    for (const AABB& c : caixas) {
        if (c.containsXZ(p)) h = std::max(h, c.max.y);
    }
    return h;
}

// Ponto plano e desimpedido em cima do obstáculo, o mais perto possível do meio dele.
bool achaTopo(const Placement& p, const std::vector<AABB>& vizinhos, const CollectibleDef& def, float chao, Vec3& out) {
    const std::vector<AABB> partes = p.relevo.empty() ? std::vector<AABB>{p.colisao} : p.relevo;
    const Vec3 meio = p.colisao.center();
    const bool telhado = def.onde == CollectibleSpot::Telhado;
    const float folga = telhado ? kFolga : 0.0f;
    const int nx = telhado ? static_cast<int>((p.colisao.max.x - p.colisao.min.x) * 0.5f / kPassoTelhado) : 0;
    const int nz = telhado ? static_cast<int>((p.colisao.max.z - p.colisao.min.z) * 0.5f / kPassoTelhado) : 0;
    float melhor = std::numeric_limits<float>::max();
    for (int ix = -nx; ix <= nx; ++ix) {
        for (int iz = -nz; iz <= nz; ++iz) {
            Vec3 c{meio.x + static_cast<float>(ix) * kPassoTelhado, 0.0f, meio.z + static_cast<float>(iz) * kPassoTelhado};
            c.y = topoEm(partes, c);
            if (c.y < def.alturaMin || c.y > def.alturaMax || c.y <= chao) continue;
            if (!telhado && c.y - chao > kPuloMax) continue;
            const float d = distanceXZ(c, meio);
            if (d >= melhor) continue;
            bool plano = true;
            for (int k = 0; k < 8 && plano && folga > 0.0f; ++k) {
                const float a = static_cast<float>(k) * kPi / 4.0f;
                const float h = topoEm(partes, c + Vec3{std::cos(a) * folga, 0.0f, std::sin(a) * folga});
                plano = std::fabs(h - c.y) <= kDesnivel;
            }
            if (!plano) continue;
            // Nada por cima: outra parte do mesmo telhado ou um vizinho mais alto encostado.
            const bool livre = std::none_of(vizinhos.begin(), vizinhos.end(), [&](const AABB& v) {
                return v.max.y > c.y + kDesnivel && toca(c, kFolga, v);
            });
            if (!livre) continue;
            melhor = d;
            out = c;
        }
    }
    return melhor < std::numeric_limits<float>::max();
}

} // namespace

bool CollectibleDatabase::loadFromJson(const Json& root, const ItemRegistry& itens, std::string* err) {
    std::vector<CollectibleDef> lista;
    std::string atual = "?";
    try {
        feixe_ = std::max(0.0f, root.value("feixe", feixe_));
        revelar_ = std::max(0.0f, root.value("revelar", revelar_));
        for (const Json& j : root.at("pontos")) {
            atual = j.value("id", std::string("?"));
            CollectibleDef d;
            d.id = j.at("id").get<std::string>();
            d.mundo = j.value("mundo", d.mundo);
            d.distrito = j.at("distrito").get<std::string>();
            const std::string onde = j.at("onde").get<std::string>();
            if (onde == "telhado") d.onde = CollectibleSpot::Telhado;
            else if (onde == "objeto") d.onde = CollectibleSpot::Objeto;
            else throw std::runtime_error("'onde' deve ser telhado ou objeto: " + onde);
            d.modelos = j.value("modelos", d.modelos);
            if (j.contains("altura")) {
                d.alturaMin = j["altura"].at(0).get<float>();
                d.alturaMax = j["altura"].at(1).get<float>();
                if (d.alturaMin > d.alturaMax) throw std::runtime_error("altura invertida");
            }
            d.distanciaMax = j.value("distancia_max", d.distanciaMax);
            d.itens = j.at("itens").get<std::vector<std::string>>();
            if (d.itens.empty()) throw std::runtime_error("sem itens");
            for (const std::string& i : d.itens) {
                const ItemDef* def = itens.find(i);
                if (!def || def->chave()) throw std::runtime_error("item inexistente ou de missão: " + i);
            }
            for (const CollectibleDef& o : lista) {
                if (o.id == d.id) throw std::runtime_error("id repetido");
            }
            lista.push_back(std::move(d));
        }
    } catch (const std::exception& e) {
        if (err) *err = "coletaveis.json inválido (ponto '" + atual + "'): " + e.what();
        return false;
    }
    defs_ = std::move(lista);
    return true;
}

const CollectibleDef* CollectibleDatabase::find(const std::string& id) const {
    for (const CollectibleDef& d : defs_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

std::vector<CollectibleSite> placeCollectibles(const CollectibleDatabase& db, const std::string& mundo,
                                               const CityLayout& cidade, std::vector<std::string>* avisos) {
    std::vector<CollectibleSite> out;
    const Vec3 partida = cidade.spawnPoint();
    World fisica;  // os mesmos obstáculos e pisos do jogo, sem mais nada
    cidade.applyTo(fisica);
    for (const CollectibleDef& def : db.all()) {
        if (def.mundo != mundo) continue;
        const int distrito = cidade.districtIndex(def.distrito);
        CollectibleSite melhor;
        float nota = -1.0f;
        for (const Placement& p : cidade.instancias) {
            const bool predio = p.tipo == PlacementKind::Predio;
            if (!p.colide || p.distrito != distrito || predio != (def.onde == CollectibleSpot::Telhado)) continue;
            if (p.tipo == PlacementKind::Carro || p.tipo == PlacementKind::Horizonte) continue;  // carro sai do lugar
            if (!def.modelos.empty() && std::find(def.modelos.begin(), def.modelos.end(), p.modelo) == def.modelos.end()) continue;
            const Vec3 meio = p.colisao.center();
            if (!cidade.limites.containsXZ(meio)) continue;
            // Nota: distância ao vizinho mais próximo. Só mede o telhado de quem ainda pode ganhar.
            float n = distanceXZ(meio, partida);
            if (def.distanciaMax > 0.0f && n > def.distanciaMax) continue;
            for (const CollectibleSite& s : out) n = std::min(n, distanceXZ(meio, s.pos));
            if (n <= nota) continue;
            std::vector<AABB> vizinhos;
            for (const AABB& c : fisica.colliders()) {
                if (c.min.x < p.colisao.max.x + 1.0f && c.max.x > p.colisao.min.x - 1.0f &&
                    c.min.z < p.colisao.max.z + 1.0f && c.max.z > p.colisao.min.z - 1.0f) {
                    vizinhos.push_back(c);
                }
            }
            Vec3 pos;
            if (!achaTopo(p, vizinhos, def, fisica.groundHeight(meio), pos)) continue;
            nota = n;
            melhor.pos = pos;
            melhor.def = &def;
        }
        if (!melhor.def) {
            if (avisos) avisos->push_back("coletável '" + def.id + "': nenhum lugar serve em " + def.distrito);
            continue;
        }
        out.push_back(melhor);
    }
    return out;
}

const ItemDef* collectibleItem(const CollectibleDef& def, const ItemRegistry& itens, const std::string& racaId) {
    for (const std::string& id : def.itens) {
        const ItemDef* d = itens.find(id);
        if (!d) continue;
        const std::vector<std::string>& r = d->requisitos.racas;
        if (r.empty() || std::find(r.begin(), r.end(), racaId) != r.end()) return d;
    }
    return def.itens.empty() ? nullptr : itens.find(def.itens.front());
}

Json collectedToJson(const std::set<std::string>& pegos) {
    return Json(std::vector<std::string>(pegos.begin(), pegos.end()));
}

std::set<std::string> collectedFromJson(const Json& j) {
    std::set<std::string> out;
    if (!j.is_array()) return out;
    for (const Json& e : j) {
        if (e.is_string()) out.insert(e.get<std::string>());
    }
    return out;
}

} // namespace warlock
