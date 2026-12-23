#include "campaign/Area.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "city/CityLayout.hpp"

namespace warlock {

bool AreaDef::visible(const std::set<std::string>& flags) const {
    return std::all_of(aparece.begin(), aparece.end(), [&](const std::string& f) { return flags.count(f) > 0; });
}

bool AreaDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool AreaDatabase::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<AreaDef> lista;
        for (const Json& j : root.at("areas")) {
            AreaDef a;
            a.id = j.at("id").get<std::string>();
            a.nome = j.at("nome").get<std::string>();
            a.mundo = j.value("mundo", a.mundo);
            a.distrito = j.at("distrito").get<std::string>();
            a.raio = j.value("raio", a.raio);
            if (a.raio < 2.0f) throw std::runtime_error("'" + a.id + "' com raio menor que 2");
            if (j.contains("cor")) {
                for (size_t i = 0; i < 3; ++i) a.cor[i] = std::clamp(j["cor"].at(i).get<int>(), 0, 255);
            }
            if (j.contains("aparece")) a.aparece = j["aparece"].get<std::vector<std::string>>();
            a.acesso = j.at("acesso").get<std::string>();
            a.negado = j.at("negado").get<std::string>();
            a.vidaPorSegundo = j.value("vida_por_segundo", 0.0f);
            a.energiaPorSegundo = j.value("energia_por_segundo", 0.0f);
            for (const AreaDef& b : lista) {
                if (b.id == a.id) throw std::runtime_error("área duplicada: " + a.id);
            }
            lista.push_back(std::move(a));
        }
        areas_ = std::move(lista);
    } catch (const std::exception& e) {
        if (err) *err = std::string("areas.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const AreaDef* AreaDatabase::find(const std::string& id) const {
    for (const AreaDef& a : areas_) {
        if (a.id == id) return &a;
    }
    return nullptr;
}

namespace {

// Há uma linha reta livre de `c` até a borda do quarteirão?
bool reachable(const CityLayout& cidade, const RectXZ& q, const Vec3& c) {
    const Vec3 bordas[4] = {{q.x0, 0, c.z}, {q.x1, 0, c.z}, {c.x, 0, q.z0}, {c.x, 0, q.z1}};
    for (const Vec3& b : bordas) {
        const float dist = distanceXZ(b, c);
        const int passos = std::max(1, static_cast<int>(std::ceil(dist / 0.5f)));
        bool livre = true;
        for (int i = 1; i <= passos && livre; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(passos);
            livre = cidade.isFree({c.x + (b.x - c.x) * t, 0.0f, c.z + (b.z - c.z) * t}, 0.6f);
        }
        if (livre) return true;
    }
    return false;
}

} // namespace

bool placeArea(const CityLayout& cidade, const AreaDef& def, const std::vector<AreaAvoid>& evitar, AreaSite& out) {
    const int distrito = cidade.districtIndex(def.distrito);
    if (distrito < 0) return false;
    std::vector<const Block*> blocos;
    for (const Block& b : cidade.quarteiroes) {
        if (b.distrito == distrito) blocos.push_back(&b);
    }
    if (blocos.empty()) return false;
    // FNV-1a em vez de std::hash, que muda entre compiladores: o lugar precisa ser o mesmo.
    uint64_t h = 1469598103934665603ull;
    for (const char ch : def.id) h = (h ^ static_cast<unsigned char>(ch)) * 1099511628211ull;
    Random rng(cidade.seed ^ h);
    const size_t inicio = static_cast<size_t>(rng.rangeInt(0, static_cast<int>(blocos.size()) - 1));
    for (float raio = def.raio; raio >= def.raio * 0.5f; raio -= 0.5f) {
        const float folga = raio + 0.8f;  // cabe o jogador entre a barreira e a parede
        for (size_t i = 0; i < blocos.size(); ++i) {
            const RectXZ& q = blocos[(inicio + i) % blocos.size()]->calcada;
            for (float x = q.x0 + raio; x <= q.x1 - raio; x += 1.0f) {
                for (float z = q.z0 + raio; z <= q.z1 - raio; z += 1.0f) {
                    const Vec3 p{x, 0.0f, z};
                    const bool longe = std::all_of(evitar.begin(), evitar.end(), [&](const AreaAvoid& e) {
                        return distanceXZ(p, e.pos) >= raio + e.raio;
                    });
                    if (!longe || !cidade.isFree(p, folga) || !reachable(cidade, q, p)) continue;
                    out = {&def, p, raio};
                    return true;
                }
            }
        }
    }
    return false;
}

bool pushOutOfArea(const AreaSite& area, float raioCorpo, Vec3& p) {
    const float minimo = area.raio + raioCorpo;
    Vec3 d{p.x - area.pos.x, 0.0f, p.z - area.pos.z};
    const float dist = lengthXZ(d);
    if (dist >= minimo - 1e-3f) return false;  // encostado na barreira já está fora
    if (dist < 1e-3f) d = {1.0f, 0.0f, 0.0f};
    const Vec3 n = normalizeXZ(d);
    p.x = area.pos.x + n.x * minimo;
    p.z = area.pos.z + n.z * minimo;
    return true;
}

} // namespace warlock
