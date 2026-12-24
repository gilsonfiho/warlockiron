#include "realm/EldoriaGenerator.hpp"

#include <algorithm>
#include <cmath>
#include <exception>

#include "core/Random.hpp"
#include "realm/Realm.hpp"

namespace warlock {
namespace {

void setError(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

std::vector<WeightedId> readWeighted(const Json& j, const char* key) {
    std::vector<WeightedId> out;
    if (!j.contains(key) || !j[key].is_array()) return out;
    for (const Json& e : j[key]) {
        WeightedId w;
        if (e.is_string()) {
            w.id = e.get<std::string>();
        } else {
            w.id = e.at("modelo").get<std::string>();
            w.peso = e.value("peso", 1.0f);
        }
        if (w.peso > 0.0f) out.push_back(w);
    }
    return out;
}

Rgb readColor(const Json& j, const char* key, Rgb fallback) {
    if (!j.contains(key) || !j[key].is_string()) return fallback;
    Rgb c;
    return parseHexColor(j[key].get<std::string>(), c) ? c : fallback;
}

void readRange(const Json& j, const char* key, float& lo, float& hi) {
    if (j.contains(key) && j[key].is_array() && j[key].size() >= 2) {
        lo = j[key][0].get<float>();
        hi = std::max(lo, j[key][1].get<float>());
    }
}

Vec3 rotateY(const Vec3& v, float yaw) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}

AABB rotatedBox(const Vec3& mn, const Vec3& mx, const Vec3& escala, float yaw) {
    AABB out{{1e30f, mn.y * escala.y, 1e30f}, {-1e30f, mx.y * escala.y, -1e30f}};
    for (int i = 0; i < 4; ++i) {
        const Vec3 local{(i & 1) ? mx.x * escala.x : mn.x * escala.x, 0.0f,
                         (i & 2) ? mx.z * escala.z : mn.z * escala.z};
        const Vec3 r = rotateY(local, yaw);
        out.min.x = std::min(out.min.x, r.x);
        out.min.z = std::min(out.min.z, r.z);
        out.max.x = std::max(out.max.x, r.x);
        out.max.z = std::max(out.max.z, r.z);
    }
    return out;
}

AABB translated(const AABB& b, const Vec3& p) { return {b.min + p, b.max + p}; }

bool overlapXZ(const AABB& a, const AABB& b, float margem) {
    return a.min.x - margem < b.max.x && a.max.x + margem > b.min.x && a.min.z - margem < b.max.z &&
           a.max.z + margem > b.min.z;
}

float distToBoxXZ(const Vec3& p, const AABB& b) {
    const float dx = std::max({b.min.x - p.x, 0.0f, p.x - b.max.x});
    const float dz = std::max({b.min.z - p.z, 0.0f, p.z - b.max.z});
    return std::sqrt(dx * dx + dz * dz);
}

PlacementKind kindFor(const std::string& categoria) {
    if (categoria == "predio") return PlacementKind::Predio;
    if (categoria == "poste") return PlacementKind::Poste;
    if (categoria == "arvore" || categoria == "planta" || categoria == "pedra") return PlacementKind::Vegetacao;
    return PlacementKind::Prop;
}

// Gera o mapa com um fluxo de números por etapa.
class Builder {
public:
    Builder(uint64_t seed, const EldoriaDefs& defs) : defs_(defs), seed_(seed), rng_(seed) {}

    EldoriaWorld run() {
        buildGrid();
        buildAnchor();
        buildTerraces();
        rng_.reseed(seed_ ^ 0x5354u);
        placeStructures();
        rng_.reseed(seed_ ^ 0x5645u);
        placeNature();
        rng_.reseed(seed_ ^ 0x484Fu);
        placeHorizon();
        return std::move(out_);
    }

private:
    CityLayout& L() { return out_.layout; }

    void buildGrid() {
        CityLayout& c = L();
        c.seed = seed_;
        c.config = defs_.cidade.mundo;
        c.distritos = defs_.cidade.distritos;
        const int nz = static_cast<int>(defs_.mapa.size());
        const int nx = static_cast<int>(defs_.mapa.front().size());
        const float cell = defs_.tamanhoCelula;
        c.origem = {-0.5f * cell * static_cast<float>(nx), 0.0f, -0.5f * cell * static_cast<float>(nz)};
        c.quarteiroes.resize(static_cast<size_t>(nx * nz));
        celulas_.assign(c.distritos.size(), {});
        for (int linha = 0; linha < nz; ++linha) {
            const int iz = nz - 1 - linha;  // primeira linha do texto = norte (+Z)
            for (int ix = 0; ix < nx; ++ix) {
                const char letra = defs_.mapa[static_cast<size_t>(linha)][static_cast<size_t>(ix)];
                const auto it = defs_.legenda.find(letra);
                const int d = it == defs_.legenda.end() ? 0 : c.districtIndex(it->second);
                Block b;
                b.ix = ix;
                b.iz = iz;
                b.distrito = std::max(0, d);
                const float x0 = c.origem.x + static_cast<float>(ix) * cell;
                const float z0 = c.origem.z + static_cast<float>(iz) * cell;
                b.calcada = {x0, z0, x0 + cell, z0 + cell};
                b.interior = b.calcada;
                c.quarteiroes[static_cast<size_t>(iz * nx + ix)] = b;
                celulas_[static_cast<size_t>(b.distrito)].push_back(b.calcada);
            }
        }
        c.limites.min = c.origem;
        c.limites.max = {c.origem.x + cell * static_cast<float>(nx), 400.0f, c.origem.z + cell * static_cast<float>(nz)};
        // Caixa e centro de cada região.
        caixas_.assign(c.distritos.size(), RectXZ{1e30f, 1e30f, -1e30f, -1e30f});
        for (size_t d = 0; d < celulas_.size(); ++d) {
            for (const RectXZ& r : celulas_[d]) {
                RectXZ& k = caixas_[d];
                k.x0 = std::min(k.x0, r.x0);
                k.z0 = std::min(k.z0, r.z0);
                k.x1 = std::max(k.x1, r.x1);
                k.z1 = std::max(k.z1, r.z1);
            }
        }
    }

    Vec3 regionCenter(int d) const {
        const auto& cs = celulas_[static_cast<size_t>(d)];
        if (cs.empty()) return {};
        Vec3 soma{};
        for (const RectXZ& r : cs) soma = soma + r.center();
        return soma / static_cast<float>(cs.size());
    }

    void buildAnchor() {
        CityLayout& c = L();
        const EldoriaAnchor& a = defs_.ancora;
        int d = c.districtIndex(a.distrito);
        if (d < 0) d = 0;
        const Vec3 centro = regionCenter(d);
        Portal& p = out_.ancora;
        p.raio = a.raio;
        p.pos = {centro.x, a.raio + 0.25f, centro.z};
        p.yaw = a.yaw;
        p.corA = a.corA;
        p.corB = a.corB;
        p.fase = 0.0f;
        p.distrito = d;
        c.temChegada = true;
        c.chegada = arrivalPoint(p.pos, p.yaw, 6.5f);
        c.yawChegada = arrivalYaw(p.yaw);
    }

    void buildTerraces() {
        CityLayout& c = L();
        for (const EldoriaRegion& r : defs_.regioes) {
            if (r.terracos.niveis <= 0) continue;
            const int d = c.districtIndex(r.distrito);
            if (d < 0) continue;
            const RectXZ box = caixas_[static_cast<size_t>(d)];
            for (int k = 1; k <= r.terracos.niveis; ++k) {
                const float m = r.terracos.recuo * static_cast<float>(k);
                const RectXZ a{box.x0 + m, box.z0 + m, box.x1 - m, box.z1 - m};
                if (a.width() < 6.0f || a.depth() < 6.0f) break;
                Platform t;
                t.area = a;
                t.altura = defs_.alturaChao + r.terracos.altura * static_cast<float>(k);
                t.textura = r.terracos.textura;
                t.distrito = d;
                c.plataformas.push_back(t);
            }
        }
    }

    float heightAt(const Vec3& p) const {
        float h = defs_.alturaChao;
        for (const Platform& t : out_.layout.plataformas) {
            if (t.area.contains(p)) h = std::max(h, t.altura);
        }
        return h;
    }

    // A pegada inteira fica num nível só (sem casa pendurada na borda do terraço)
    // e dentro da região.
    bool footprintOk(const AABB& b, int distrito) const {
        const Vec3 cantos[5] = {{b.min.x, 0, b.min.z}, {b.max.x, 0, b.min.z}, {b.min.x, 0, b.max.z},
                                {b.max.x, 0, b.max.z}, b.center()};
        const float h0 = heightAt(cantos[4]);
        for (const Vec3& p : cantos) {
            if (out_.layout.districtIndexAt(p) != distrito) return false;
            if (std::fabs(heightAt(p) - h0) > 1e-3f) return false;
            if (p.x < out_.layout.limites.min.x + 2.0f || p.x > out_.layout.limites.max.x - 2.0f ||
                p.z < out_.layout.limites.min.z + 2.0f || p.z > out_.layout.limites.max.z - 2.0f) {
                return false;
            }
        }
        return true;
    }

    bool overlapsSolid(const AABB& b, float margem) const {
        for (const Placement& p : out_.layout.instancias) {
            if (p.tipo == PlacementKind::Horizonte) continue;
            if (!p.colide && p.tipo == PlacementKind::Vegetacao) continue;  // plantas baixas não bloqueiam
            if (overlapXZ(b, p.colide ? p.colisao : p.caixa, margem)) return true;
        }
        return false;
    }

    bool inClearing(const AABB& b) const {
        return distToBoxXZ(out_.ancora.pos, b) < defs_.ancora.clareira;
    }

    const std::string* pick(const std::vector<WeightedId>& lista) {
        float total = 0.0f;
        for (const WeightedId& w : lista) total += w.peso;
        if (total <= 0.0f) return nullptr;
        float r = rng_.range(0.0f, total);
        for (const WeightedId& w : lista) {
            r -= w.peso;
            if (r <= 0.0f) return &w.id;
        }
        return &lista.back().id;
    }

    // Caixa de colisão (ou visual) de um modelo nesta posição, sem instanciar.
    bool footprint(const std::string& modelo, const Vec3& pos, float yaw, float esc, AABB* out) const {
        const ModelDef* m = defs_.cidade.findModel(modelo);
        if (!m) return false;
        const Vec3 e{m->escala * esc, m->escala * esc, m->escala * esc};
        *out = translated(m->temCaixaColisao ? rotatedBox(m->colisaoMin, m->colisaoMax, e, yaw)
                                             : rotatedBox(m->min, m->max, e, yaw),
                          pos);
        return true;
    }

    int place(const std::string& modelo, PlacementKind tipo, Vec3 pos, float yaw, float esc, int distrito) {
        const ModelDef* m = defs_.cidade.findModel(modelo);
        if (!m) return -1;
        if (tipo != PlacementKind::Horizonte) pos.y = heightAt(pos);
        Placement p;
        p.modelo = modelo;
        p.tipo = tipo;
        p.pos = pos;
        p.yaw = yaw;
        p.escala = {m->escala * esc, m->escala * esc, m->escala * esc};
        p.caixa = translated(rotatedBox(m->min, m->max, p.escala, yaw), pos);
        p.colide = m->colisao && tipo != PlacementKind::Horizonte;
        p.colisao = m->temCaixaColisao ? translated(rotatedBox(m->colisaoMin, m->colisaoMax, p.escala, yaw), pos)
                                       : p.caixa;
        p.colisao.min.y = std::max(0.0f, p.colisao.min.y);
        if (p.colide) {
            for (const auto& t : m->telhado) {  // [#128]
                p.relevo.push_back(translated(rotatedBox({t[0], 0.0f, t[1]}, {t[2], t[4], t[3]}, p.escala, yaw), pos));
            }
        }
        p.distrito = distrito;
        if (tipo == PlacementKind::Vegetacao && distrito >= 0 &&
            distrito < static_cast<int>(out_.layout.distritos.size())) {
            p.tinta = out_.layout.distritos[static_cast<size_t>(distrito)].vegetacao;
            p.emissivo = 0.03f;
        }
        out_.layout.instancias.push_back(std::move(p));
        return static_cast<int>(out_.layout.instancias.size()) - 1;
    }

    Vec3 randomPointIn(int d) {
        const auto& cs = celulas_[static_cast<size_t>(d)];
        const RectXZ& r = cs[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(cs.size()) - 1))];
        return {rng_.range(r.x0, r.x1), 0.0f, rng_.range(r.z0, r.z1)};
    }

    void placeStructures() {
        CityLayout& c = L();
        for (const EldoriaRegion& r : defs_.regioes) {
            const int d = c.districtIndex(r.distrito);
            if (d < 0 || celulas_[static_cast<size_t>(d)].empty()) continue;
            const Vec3 centro = regionCenter(d);
            std::vector<int> colocadas;
            for (const EldoriaStructure& s : r.estruturas) {
                const ModelDef* m = defs_.cidade.findModel(s.modelo);
                if (!m) continue;
                const int n = rng_.rangeInt(s.minimo, std::max(s.minimo, s.maximo));
                for (int i = 0; i < n; ++i) {
                    for (int t = 0; t < 60; ++t) {
                        Vec3 pos;
                        if (s.centro && i == 0 && t < 10) {
                            pos = centro + Vec3{rng_.range(-2.0f, 2.0f), 0.0f, rng_.range(-2.0f, 2.0f)} *
                                               static_cast<float>(t);
                        } else if (s.anelMax > 0.0f) {
                            const float ang = rng_.range(0.0f, 2.0f * kPi);
                            const float dist = rng_.range(s.anelMin, s.anelMax);
                            pos = {out_.ancora.pos.x + std::sin(ang) * dist, 0.0f,
                                   out_.ancora.pos.z + std::cos(ang) * dist};
                        } else {
                            pos = randomPointIn(d);
                        }
                        // Fachada virada para o centro da região (ou para o portal).
                        const Vec3 alvo = s.anelMax > 0.0f ? out_.ancora.pos : centro;
                        float yaw = distanceXZ(alvo, pos) > 0.5f ? yawFromDirection(alvo - pos) : rng_.range(0.0f, 2.0f * kPi);
                        yaw += m->frenteYaw + rng_.range(-0.25f, 0.25f);
                        AABB caixa;
                        footprint(s.modelo, pos, yaw, s.escala, &caixa);
                        if (!footprintOk(caixa, d)) continue;
                        if (s.anelMax <= 0.0f && inClearing(caixa)) continue;
                        if (overlapsSolid(caixa, m->categoria == "predio" ? 3.0f : 1.2f)) continue;
                        const int idx = place(s.modelo, kindFor(m->categoria), pos, yaw, s.escala, d);
                        if (idx >= 0) colocadas.push_back(idx);
                        break;
                    }
                }
            }
            // Luzes (lanternas e fogueiras) e props em volta das estruturas.
            for (int idx : colocadas) {
                const Placement base = c.instancias[static_cast<size_t>(idx)];
                const Vec3 frente = directionFromYaw(base.yaw);
                const float meio = 0.5f * std::max(base.caixa.size().x, base.caixa.size().z);
                if (r.luzes.chance > 0.0f && rng_.chance(r.luzes.chance)) {
                    CityLight luz;
                    luz.pos = base.caixa.center() + frente * (meio + 1.2f);
                    luz.pos.y = base.pos.y + 2.2f;
                    luz.cor = r.luzes.cor;
                    luz.raio = r.luzes.raio;
                    luz.intensidade = r.luzes.intensidade;
                    luz.fase = rng_.range(0.0f, 2.0f * kPi);
                    luz.tremor = rng_.range(0.15f, 0.35f);  // chama
                    c.luzes.push_back(luz);
                }
                for (int k = 0; k < r.propsPorEstrutura && !r.props.empty(); ++k) {
                    const std::string* id = pick(r.props);
                    if (!id) break;
                    for (int t = 0; t < 8; ++t) {
                        const float ang = rng_.range(0.0f, 2.0f * kPi);
                        const float dist = meio + rng_.range(1.0f, 3.5f);
                        const Vec3 pos = base.caixa.center() + Vec3{std::sin(ang) * dist, 0.0f, std::cos(ang) * dist};
                        const float yaw = rng_.range(0.0f, 2.0f * kPi);
                        AABB caixa;
                        if (!footprint(*id, pos, yaw, 1.0f, &caixa)) break;
                        if (!footprintOk(caixa, d) || inClearing(caixa) || overlapsSolid(caixa, 0.4f)) continue;
                        const ModelDef* pm = defs_.cidade.findModel(*id);
                        place(*id, kindFor(pm->categoria), pos, yaw, 1.0f, d);
                        break;
                    }
                }
            }
        }
    }

    void scatter(int d, const std::vector<WeightedId>& lista, float densidade, float margem, bool solido) {
        if (lista.empty() || densidade <= 0.0f) return;
        float area = 0.0f;
        for (const RectXZ& r : celulas_[static_cast<size_t>(d)]) area += r.width() * r.depth();
        const int n = static_cast<int>(densidade * area / 100.0f);
        for (int i = 0; i < n; ++i) {
            const std::string* id = pick(lista);
            if (!id) return;
            const ModelDef* m = defs_.cidade.findModel(*id);
            if (!m) continue;
            const float esc = rng_.range(0.8f, 1.3f);
            const float yaw = rng_.range(0.0f, 2.0f * kPi);
            for (int t = 0; t < 4; ++t) {
                const Vec3 pos = randomPointIn(d);
                AABB caixa;
                footprint(*id, pos, yaw, esc, &caixa);
                const bool bloqueia = solido && m->colisao;
                if (bloqueia && inClearing(caixa)) continue;
                if (distanceXZ(pos, out_.ancora.pos) < out_.ancora.raio + 2.5f) continue;  // o anel fica livre
                if (overlapsSolid(caixa, margem)) continue;
                if (out_.layout.districtIndexAt(pos) != d) continue;
                place(*id, PlacementKind::Vegetacao, pos, yaw, esc, d);
                break;
            }
        }
    }

    void placeNature() {
        CityLayout& c = L();
        for (const EldoriaRegion& r : defs_.regioes) {
            const int d = c.districtIndex(r.distrito);
            if (d < 0 || celulas_[static_cast<size_t>(d)].empty()) continue;
            const District& dist = c.distritos[static_cast<size_t>(d)];
            scatter(d, r.pedrasLista, r.pedras, 1.0f, true);
            scatter(d, dist.arvores, r.arvores, 2.2f, true);
            scatter(d, r.plantasLista, r.plantas, 0.2f, false);
        }
    }

    void placeHorizon() {
        const EldoriaHorizon& h = defs_.horizonte;
        if (h.modelos.empty()) return;
        const AABB& lim = out_.layout.limites;
        for (int anel = 0; anel < h.aneis; ++anel) {
            const float t = h.aneis <= 1 ? 0.0f : static_cast<float>(anel) / static_cast<float>(h.aneis - 1);
            const float afast = h.distMin + (h.distMax - h.distMin) * t;
            const RectXZ r{lim.min.x - afast, lim.min.z - afast, lim.max.x + afast, lim.max.z + afast};
            const float comps[2] = {r.width(), r.depth()};
            for (int lado = 0; lado < 4; ++lado) {
                const float comp = comps[lado < 2 ? 0 : 1];
                for (float s = rng_.range(0.0f, h.espacoMin); s < comp; s += rng_.range(h.espacoMin, h.espacoMax)) {
                    Vec3 pos;
                    switch (lado) {
                    case 0: pos = {r.x0 + s, 0.0f, r.z1}; break;
                    case 1: pos = {r.x1 - s, 0.0f, r.z0}; break;
                    case 2: pos = {r.x1, 0.0f, r.z0 + s}; break;
                    default: pos = {r.x0, 0.0f, r.z1 - s}; break;
                    }
                    pos.x += rng_.range(-8.0f, 8.0f);
                    pos.z += rng_.range(-8.0f, 8.0f);
                    const std::string* id = pick(h.modelos);
                    if (!id) continue;
                    const float e = rng_.range(h.escalaMin, h.escalaMax) * (1.0f + 0.35f * static_cast<float>(anel));
                    place(*id, PlacementKind::Horizonte, pos, rng_.range(0.0f, 2.0f * kPi), e, -1);
                }
            }
        }
    }

    const EldoriaDefs& defs_;
    uint64_t seed_;
    Random rng_;
    EldoriaWorld out_;
    std::vector<std::vector<RectXZ>> celulas_;  // por distrito
    std::vector<RectXZ> caixas_;                // por distrito
};

} // namespace

// --- EldoriaDefs ---------------------------------------------------------------
bool EldoriaDefs::loadFromFile(const std::string& path, const CityDefs& base, const Json& arcanoBase,
                                std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, base, arcanoBase, err);
}

const EldoriaRegion* EldoriaDefs::region(const std::string& distrito) const {
    for (const EldoriaRegion& r : regioes) {
        if (r.distrito == distrito) return &r;
    }
    return nullptr;
}

bool EldoriaDefs::loadFromJson(const Json& root, const CityDefs& base, const Json& arcanoBase, std::string* err) {
    try {
        EldoriaDefs v;
        v.seed = root.value("seed", v.seed);
        if (root.contains("grade")) {
            const Json& g = root["grade"];
            v.tamanhoCelula = std::max(12.0f, g.value("tamanho_celula", v.tamanhoCelula));
            v.alturaChao = std::max(0.005f, g.value("altura_chao", v.alturaChao));
            v.larguraBorda = std::max(0.5f, g.value("largura_borda", v.larguraBorda));
        }
        v.mapa = root.at("mapa").get<std::vector<std::string>>();
        if (v.mapa.empty() || v.mapa.front().empty()) {
            setError(err, "eldoria.json: mapa vazio");
            return false;
        }
        for (const std::string& linha : v.mapa) {
            if (linha.size() != v.mapa.front().size()) {
                setError(err, "eldoria.json: todas as linhas do mapa precisam ter o mesmo tamanho");
                return false;
            }
        }
        for (auto it = root.at("legenda").begin(); it != root.at("legenda").end(); ++it) {
            if (it.key().size() != 1) {
                setError(err, "eldoria.json: legenda com chave de mais de uma letra: " + it.key());
                return false;
            }
            v.legenda[it.key()[0]] = it.value().get<std::string>();
        }

        // Distritos (formato de distritos.json) e catálogo = cidade + extras.
        v.cidade = base;
        if (!v.cidade.loadDistrictsJson(root, err)) return false;
        if (root.contains("modelos")) {
            CityDefs extras;
            if (!extras.loadModelsJson(Json{{"modelos", root["modelos"]}}, err)) return false;
            for (auto& [id, m] : extras.modelos) v.cidade.modelos[id] = m;
        }
        CityConfig& c = v.cidade.mundo;
        c.seed = v.seed;
        c.quarteiroesX = static_cast<int>(v.mapa.front().size());
        c.quarteiroesZ = static_cast<int>(v.mapa.size());
        c.tamanhoQuarteirao = v.tamanhoCelula;
        c.larguraRua = 0.0f;
        c.larguraCalcada = v.larguraBorda;
        c.alturaCalcada = v.alturaChao;
        c.faixaEstacionamento = 0.0f;
        c.anelHorizonte = false;
        c.meioFio = false;
        c.regioes.clear();
        for (const District& d : v.cidade.distritos) c.regioes.push_back(d.id);

        for (const std::string& linha : v.mapa) {
            for (const char ch : linha) {
                const auto it = v.legenda.find(ch);
                if (it == v.legenda.end()) {
                    setError(err, std::string("eldoria.json: letra sem legenda no mapa: ") + ch);
                    return false;
                }
                if (!v.cidade.findDistrict(it->second)) {
                    setError(err, "eldoria.json: região sem distrito: " + it->second);
                    return false;
                }
            }
        }

        auto checarModelo = [&](const std::string& id) {
            if (v.cidade.findModel(id)) return true;
            setError(err, "eldoria.json: modelo fora do catálogo: " + id);
            return false;
        };
        for (const Json& j : root.at("distritos")) {
            EldoriaRegion r;
            r.distrito = j.at("id").get<std::string>();
            for (const WeightedId& w : readWeighted(j, "arvores")) {
                if (!checarModelo(w.id)) return false;
            }
            if (j.contains("geracao")) {
                const Json& g = j["geracao"];
                r.arvores = std::max(0.0f, g.value("arvores", r.arvores));
                r.plantas = std::max(0.0f, g.value("plantas", r.plantas));
                r.pedras = std::max(0.0f, g.value("pedras", r.pedras));
                r.plantasLista = readWeighted(g, "plantas_lista");
                r.pedrasLista = readWeighted(g, "pedras_lista");
                r.props = readWeighted(g, "props");
                r.propsPorEstrutura = std::max(0, g.value("props_por_estrutura", 0));
                for (const auto* lista : {&r.plantasLista, &r.pedrasLista, &r.props}) {
                    for (const WeightedId& w : *lista) {
                        if (!checarModelo(w.id)) return false;
                    }
                }
                if (g.contains("estruturas")) {
                    for (const Json& e : g["estruturas"]) {
                        EldoriaStructure s;
                        s.modelo = e.at("modelo").get<std::string>();
                        if (!checarModelo(s.modelo)) return false;
                        if (e.contains("quantidade") && e["quantidade"].is_array() && e["quantidade"].size() >= 2) {
                            s.minimo = std::max(0, e["quantidade"][0].get<int>());
                            s.maximo = std::max(s.minimo, e["quantidade"][1].get<int>());
                        }
                        s.escala = std::max(0.05f, e.value("escala", s.escala));
                        s.centro = e.value("centro", false);
                        readRange(e, "anel", s.anelMin, s.anelMax);
                        r.estruturas.push_back(s);
                    }
                }
                if (g.contains("luzes")) {
                    const Json& l = g["luzes"];
                    r.luzes.cor = readColor(l, "cor", r.luzes.cor);
                    r.luzes.raio = l.value("raio", r.luzes.raio);
                    r.luzes.intensidade = l.value("intensidade", r.luzes.intensidade);
                    r.luzes.chance = clampf(l.value("chance", r.luzes.chance), 0.0f, 1.0f);
                }
                if (g.contains("terracos")) {
                    const Json& t = g["terracos"];
                    r.terracos.niveis = std::max(0, t.value("niveis", 0));
                    r.terracos.altura = std::max(0.05f, t.value("altura", r.terracos.altura));
                    r.terracos.recuo = std::max(1.0f, t.value("recuo", r.terracos.recuo));
                    r.terracos.textura = t.value("textura", r.terracos.textura);
                }
            }
            v.regioes.push_back(std::move(r));
        }

        if (root.contains("portal_ancora")) {
            const Json& a = root["portal_ancora"];
            v.ancora.distrito = a.value("distrito", std::string());
            v.ancora.yaw = a.value("yaw", 0.0f) * kPi / 180.0f;
            v.ancora.raio = std::max(0.8f, a.value("raio", v.ancora.raio));
            v.ancora.clareira = std::max(0.0f, a.value("clareira", v.ancora.clareira));
            if (a.contains("cores") && a["cores"].is_array() && a["cores"].size() >= 2) {
                parseHexColor(a["cores"][0].get<std::string>(), v.ancora.corA);
                parseHexColor(a["cores"][1].get<std::string>(), v.ancora.corB);
            }
        }
        if (v.ancora.distrito.empty() || !v.cidade.findDistrict(v.ancora.distrito)) {
            setError(err, "eldoria.json: portal_ancora.distrito inválido");
            return false;
        }
        if (root.contains("horizonte")) {
            const Json& h = root["horizonte"];
            v.horizonte.modelos = readWeighted(h, "modelos");
            for (const WeightedId& w : v.horizonte.modelos) {
                if (!checarModelo(w.id)) return false;
            }
            readRange(h, "distancia", v.horizonte.distMin, v.horizonte.distMax);
            readRange(h, "espaco", v.horizonte.espacoMin, v.horizonte.espacoMax);
            readRange(h, "escala", v.horizonte.escalaMin, v.horizonte.escalaMax);
            v.horizonte.espacoMin = std::max(5.0f, v.horizonte.espacoMin);
            v.horizonte.aneis = std::max(0, h.value("aneis", v.horizonte.aneis));
        }

        // Arcano: o de Eldoria troca distritos e céu do arcano.json da cidade.
        v.arcano = arcanoBase.is_object() ? arcanoBase : Json::object();
        if (root.contains("arcano")) {
            const Json& a = root["arcano"];
            if (a.contains("distritos")) v.arcano["distritos"] = a["distritos"];
            if (a.contains("ceu")) v.arcano["ceu"] = a["ceu"];
        }
        *this = std::move(v);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("eldoria.json inválido: ") + e.what());
        return false;
    }
}

EldoriaWorld generateEldoria(uint64_t seed, const EldoriaDefs& defs) {
    if (defs.mapa.empty()) return {};
    return Builder(seed, defs).run();
}

} // namespace warlock
