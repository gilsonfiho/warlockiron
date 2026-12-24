#include "city/CityGenerator.hpp"

#include <cmath>

namespace warlock {
namespace {

// Lados de um quarteirão: 0 norte (+Z), 1 sul (-Z), 2 leste (+X), 3 oeste (-X).
const Vec3 kLados[4] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}};

Vec3 rotateY(const Vec3& v, float yaw) {
    const float c = std::cos(yaw);
    const float s = std::sin(yaw);
    return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z};
}

// Caixa (em metros, relativa à origem do modelo) depois de escala e giro.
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
    return a.min.x - margem < b.max.x && a.max.x + margem > b.min.x &&
           a.min.z - margem < b.max.z && a.max.z + margem > b.min.z;
}

int utf8Length(const std::string& s) {
    int n = 0;
    for (const char ch : s) {
        if ((static_cast<unsigned char>(ch) & 0xC0) != 0x80) ++n;
    }
    return n;
}

RectXZ shrink(const RectXZ& r, float m) { return {r.x0 + m, r.z0 + m, r.x1 - m, r.z1 - m}; }

PlacementKind kindFor(const std::string& categoria) {
    if (categoria == "predio") return PlacementKind::Predio;
    if (categoria == "carro") return PlacementKind::Carro;
    if (categoria == "poste") return PlacementKind::Poste;
    if (categoria == "arvore" || categoria == "planta" || categoria == "pedra") {
        return PlacementKind::Vegetacao;
    }
    return PlacementKind::Prop;
}

} // namespace

CityGenerator::CityGenerator(uint64_t seed, const CityDefs& defs) : defs_(defs), rng_(seed) {
    layout_.seed = seed;
}

CityLayout generateCity(uint64_t seed, const CityDefs& defs) {
    return CityGenerator(seed, defs).generate();
}

CityLayout CityGenerator::generate() {
    const CityConfig& c = defs_.mundo;
    layout_.config = c;
    layout_.distritos = defs_.distritos;
    if (layout_.distritos.empty()) {
        District d;
        d.id = "centro_neon";
        d.nome = "Centro Neon";
        layout_.distritos.push_back(d);
    }

    const int nx = c.quarteiroesX;
    const int nz = c.quarteiroesZ;
    const float cell = c.tamanhoQuarteirao;
    const float meiaRua = c.larguraRua * 0.5f;
    layout_.origem = {-static_cast<float>(nx) * cell * 0.5f, 0.0f,
                      -static_cast<float>(nz) * cell * 0.5f};
    layout_.limites.min = {layout_.origem.x - meiaRua, 0.0f, layout_.origem.z - meiaRua};
    layout_.limites.max = {layout_.origem.x + static_cast<float>(nx) * cell + meiaRua, 400.0f,
                           layout_.origem.z + static_cast<float>(nz) * cell + meiaRua};

    assignDistricts();
    buildStreets();

    for (int iz = 0; iz < nz; ++iz) {
        for (int ix = 0; ix < nx; ++ix) {
            Block b;
            b.ix = ix;
            b.iz = iz;
            b.distrito = colunaDistrito_[static_cast<size_t>(iz * nx + ix)];
            const float x0 = layout_.origem.x + static_cast<float>(ix) * cell;
            const float z0 = layout_.origem.z + static_cast<float>(iz) * cell;
            b.calcada = {x0 + meiaRua, z0 + meiaRua, x0 + cell - meiaRua, z0 + cell - meiaRua};
            b.interior = shrink(b.calcada, c.larguraCalcada);
            layout_.quarteiroes.push_back(b);
        }
    }
    for (Block& b : layout_.quarteiroes) fillBlock(b);
    addSkyline();
    return std::move(layout_);
}

void CityGenerator::assignDistricts() {
    const CityConfig& c = defs_.mundo;
    const int nx = c.quarteiroesX;
    const int nz = c.quarteiroesZ;

    std::vector<int> regioes;
    for (size_t i = 0; i < c.regioes.size(); ++i) {
        int idx = layout_.districtIndex(c.regioes[i]);
        if (idx < 0) idx = static_cast<int>(i % layout_.distritos.size());
        regioes.push_back(idx);
    }
    if (regioes.empty()) regioes.push_back(0);
    const int nr = static_cast<int>(regioes.size());

    // Fronteiras entre regiões (em colunas), pelas frações acumuladas.
    std::vector<float> fracoes = c.fracoes;
    fracoes.resize(regioes.size(), 1.0f);
    float total = 0.0f;
    for (float f : fracoes) total += std::max(0.01f, f);
    std::vector<int> base;
    float acc = 0.0f;
    for (int k = 0; k + 1 < nr; ++k) {
        acc += std::max(0.01f, fracoes[static_cast<size_t>(k)]) / total;
        base.push_back(static_cast<int>(std::lround(acc * static_cast<float>(nx))));
    }

    colunaDistrito_.assign(static_cast<size_t>(nx * nz), regioes[0]);
    for (int iz = 0; iz < nz; ++iz) {
        std::vector<int> borda = base;
        for (int k = 0; k < static_cast<int>(borda.size()); ++k) {
            int& b = borda[static_cast<size_t>(k)];
            if (rng_.chance(c.chanceBordaIrregular)) b += rng_.chance(0.5f) ? 1 : -1;
            const int lo = k == 0 ? 1 : borda[static_cast<size_t>(k - 1)] + 1;
            const int hi = nx - (static_cast<int>(borda.size()) - k);
            b = std::max(lo, std::min(hi, b));
        }
        for (int ix = 0; ix < nx; ++ix) {
            int r = 0;
            while (r < static_cast<int>(borda.size()) && ix >= borda[static_cast<size_t>(r)]) ++r;
            colunaDistrito_[static_cast<size_t>(iz * nx + ix)] = regioes[static_cast<size_t>(r)];
        }
    }
}

void CityGenerator::buildStreets() {
    const CityConfig& c = defs_.mundo;
    const int nx = c.quarteiroesX;
    const int nz = c.quarteiroesZ;
    const float cell = c.tamanhoQuarteirao;
    const float h = c.larguraRua * 0.5f;
    const float f = std::min(c.faixaEstacionamento, h * 0.6f);
    const Vec3& o = layout_.origem;

    for (int i = 0; i <= nx; ++i) {
        const float x = o.x + static_cast<float>(i) * cell;
        for (int j = 0; j < nz; ++j) {
            const float z0 = o.z + static_cast<float>(j) * cell + h;
            const float z1 = o.z + static_cast<float>(j + 1) * cell - h;
            Street s;
            s.aoLongoDeX = false;
            s.area = {x - h, z0, x + h, z1};
            s.rolamento = {x - h + f, z0, x + h - f, z1};
            layout_.ruas.push_back(s);
        }
    }
    for (int j = 0; j <= nz; ++j) {
        const float z = o.z + static_cast<float>(j) * cell;
        for (int i = 0; i < nx; ++i) {
            const float x0 = o.x + static_cast<float>(i) * cell + h;
            const float x1 = o.x + static_cast<float>(i + 1) * cell - h;
            Street s;
            s.aoLongoDeX = true;
            s.area = {x0, z - h, x1, z + h};
            s.rolamento = {x0, z - h + f, x1, z + h - f};
            layout_.ruas.push_back(s);
        }
    }
    for (int j = 0; j <= nz; ++j) {
        for (int i = 0; i <= nx; ++i) {
            const float x = o.x + static_cast<float>(i) * cell;
            const float z = o.z + static_cast<float>(j) * cell;
            layout_.cruzamentos.push_back({x - h, z - h, x + h, z + h});
        }
    }
}

const std::string* CityGenerator::pick(const std::vector<WeightedId>& lista) {
    float total = 0.0f;
    for (const auto& w : lista) total += w.peso;
    if (total <= 0.0f) return nullptr;
    float r = rng_.range(0.0f, total);
    for (const auto& w : lista) {
        r -= w.peso;
        if (r <= 0.0f) return &w.id;
    }
    return &lista.back().id;
}

int CityGenerator::neighborDistrict(const Block& b, int lado) const {
    const int nx = defs_.mundo.quarteiroesX;
    const int nz = defs_.mundo.quarteiroesZ;
    int ix = b.ix;
    int iz = b.iz;
    switch (lado) {
    case 0: ++iz; break;
    case 1: --iz; break;
    case 2: ++ix; break;
    default: --ix; break;
    }
    if (ix < 0 || iz < 0 || ix >= nx || iz >= nz) return -1;
    return colunaDistrito_[static_cast<size_t>(iz * nx + ix)];
}

int CityGenerator::place(const std::string& modelo, PlacementKind tipo, const Vec3& pos,
                         float yaw, const Vec3& escalaExtra, int distrito) {
    const ModelDef* m = defs_.findModel(modelo);
    if (!m) return -1;
    Placement p;
    p.modelo = modelo;
    p.tipo = tipo;
    p.pos = pos;
    p.yaw = yaw;
    p.escala = {m->escala * escalaExtra.x, m->escala * escalaExtra.y, m->escala * escalaExtra.z};
    p.caixa = translated(rotatedBox(m->min, m->max, p.escala, yaw), pos);
    p.colide = m->colisao && tipo != PlacementKind::Horizonte;
    p.colisao = m->temCaixaColisao
                    ? translated(rotatedBox(m->colisaoMin, m->colisaoMax, p.escala, yaw), pos)
                    : p.caixa;
    p.colisao.min.y = std::max(0.0f, p.colisao.min.y);
    if (p.colide) {
        for (const auto& t : m->telhado) {  // [#128]
            p.relevo.push_back(translated(rotatedBox({t[0], 0.0f, t[1]}, {t[2], t[4], t[3]}, p.escala, yaw), pos));
        }
    }
    p.distrito = distrito;
    if (tipo == PlacementKind::Vegetacao && distrito >= 0 &&
        distrito < static_cast<int>(layout_.distritos.size())) {
        const District& d = layout_.distritos[static_cast<size_t>(distrito)];
        p.tinta = d.vegetacao;
        if (d.lotes == LotStyle::Parque) p.emissivo = 0.12f;
    }

    // Luzes embutidas no modelo (postes).
    if (!m->luzes.empty() && distrito >= 0 &&
        distrito < static_cast<int>(layout_.distritos.size())) {
        const District& d = layout_.distritos[static_cast<size_t>(distrito)];
        for (const Vec3& l : m->luzes) {
            const Vec3 local{l.x * p.escala.x, l.y * p.escala.y, l.z * p.escala.z};
            CityLight luz;
            luz.pos = pos + rotateY(local, yaw);
            const bool poste = tipo == PlacementKind::Poste;
            luz.cor = poste ? d.luzRua
                            : d.neon[static_cast<size_t>(
                                  rng_.rangeInt(0, static_cast<int>(d.neon.size()) - 1))];
            luz.raio = poste ? 18.0f : 8.0f;
            luz.intensidade = poste ? 1.3f : 1.0f;
            luz.fase = rng_.range(0.0f, 2.0f * kPi);
            luz.tremor = rng_.chance(0.06f) ? rng_.range(0.3f, 0.8f) : 0.0f;
            luz.poste = poste;
            layout_.luzes.push_back(luz);
        }
    }
    layout_.instancias.push_back(std::move(p));
    return static_cast<int>(layout_.instancias.size()) - 1;
}

bool CityGenerator::overlapsAny(const AABB& box, float margem) const {
    for (size_t i = blocoInicio_; i < layout_.instancias.size(); ++i) {
        const Placement& p = layout_.instancias[i];
        const AABB& pegada = p.colide ? p.colisao : p.caixa;
        if (overlapXZ(box, pegada, margem)) return true;
    }
    return false;
}

bool CityGenerator::fitsInside(const AABB& box, const RectXZ& r) const {
    return box.min.x >= r.x0 && box.max.x <= r.x1 && box.min.z >= r.z0 && box.max.z <= r.z1;
}

void CityGenerator::fillBlock(Block& b) {
    blocoInicio_ = layout_.instancias.size();
    const District& d = layout_.distritos[static_cast<size_t>(b.distrito)];
    switch (d.lotes) {
    case LotStyle::Pequenos: fillLotsSmall(b); break;
    case LotStyle::Medios: fillLotsMedium(b); break;
    case LotStyle::Parque: fillPark(b); break;
    }
    fillSidewalks(b);
}

namespace {

// Divide o interior em duas metades; frente de cada uma aponta para fora.
void halves(const RectXZ& r, bool aoLongoDeZ, RectXZ out[2], Vec3 frentes[2]) {
    if (aoLongoDeZ) {
        const float zm = (r.z0 + r.z1) * 0.5f;
        out[0] = {r.x0, r.z0, r.x1, zm};
        out[1] = {r.x0, zm, r.x1, r.z1};
        frentes[0] = kLados[1];
        frentes[1] = kLados[0];
    } else {
        const float xm = (r.x0 + r.x1) * 0.5f;
        out[0] = {r.x0, r.z0, xm, r.z1};
        out[1] = {xm, r.z0, r.x1, r.z1};
        frentes[0] = kLados[3];
        frentes[1] = kLados[2];
    }
}

} // namespace

void CityGenerator::fillLotsSmall(const Block& b) {
    const District& d = layout_.distritos[static_cast<size_t>(b.distrito)];
    RectXZ metade[2];
    Vec3 frente[2];
    const bool aoLongoDeZ = rng_.chance(0.5f);
    halves(b.interior, aoLongoDeZ, metade, frente);
    for (int h = 0; h < 2; ++h) {
        if (rng_.chance(0.4f)) {
            if (rng_.chance(d.densidade)) placeBuilding({metade[h], frente[h]}, d, b.distrito);
            continue;
        }
        // Dois lotes quadrados; o da ponta pode olhar para a rua lateral.
        const RectXZ& r = metade[h];
        RectXZ lotes[2];
        Vec3 laterais[2];
        if (aoLongoDeZ) {
            const float xm = (r.x0 + r.x1) * 0.5f;
            lotes[0] = {r.x0, r.z0, xm, r.z1};
            lotes[1] = {xm, r.z0, r.x1, r.z1};
            laterais[0] = kLados[3];
            laterais[1] = kLados[2];
        } else {
            const float zm = (r.z0 + r.z1) * 0.5f;
            lotes[0] = {r.x0, r.z0, r.x1, zm};
            lotes[1] = {r.x0, zm, r.x1, r.z1};
            laterais[0] = kLados[1];
            laterais[1] = kLados[0];
        }
        for (int k = 0; k < 2; ++k) {
            if (!rng_.chance(d.densidade)) continue;
            const Vec3 f = rng_.chance(0.7f) ? frente[h] : laterais[k];
            placeBuilding({lotes[k], f}, d, b.distrito);
        }
    }
    scatterLotProps(b, d, static_cast<int>(10.0f * d.densidadePropsLote));
}

void CityGenerator::fillLotsMedium(const Block& b) {
    const District& d = layout_.distritos[static_cast<size_t>(b.distrito)];
    RectXZ metade[2];
    Vec3 frente[2];
    halves(b.interior, rng_.chance(0.5f), metade, frente);
    const int principal = rng_.rangeInt(0, 1);
    for (int h = 0; h < 2; ++h) {
        const bool constroi = h == principal ? rng_.chance(d.densidade) : rng_.chance(0.35f);
        if (constroi) placeBuilding({metade[h], frente[h]}, d, b.distrito);
    }
    scatterLotProps(b, d, static_cast<int>(40.0f * d.densidadePropsLote));
}

void CityGenerator::fillPark(const Block& b) {
    const District& d = layout_.distritos[static_cast<size_t>(b.distrito)];
    // Talvez uma estrutura (casa de chá, santuário) num canto.
    if (rng_.chance(d.densidade)) {
        const RectXZ& r = b.interior;
        const float xm = (r.x0 + r.x1) * 0.5f;
        const float zm = (r.z0 + r.z1) * 0.5f;
        const int canto = rng_.rangeInt(0, 3);
        const bool leste = (canto & 1) != 0;
        const bool norte = (canto & 2) != 0;
        const RectXZ lote{leste ? xm : r.x0, norte ? zm : r.z0, leste ? r.x1 : xm, norte ? r.z1 : zm};
        const Vec3 f = rng_.chance(0.5f) ? (norte ? kLados[0] : kLados[1]) : (leste ? kLados[2] : kLados[3]);
        placeBuilding({lote, f}, d, b.distrito);
    }
    // Árvores espaçadas.
    const RectXZ area = shrink(b.interior, 2.0f);
    for (int t = 0; t < 28 && !d.arvores.empty(); ++t) {
        const std::string* id = pick(d.arvores);
        if (!id) break;
        const ModelDef* m = defs_.findModel(*id);
        if (!m) continue;
        const float s = rng_.range(0.8f, 1.25f);
        const Vec3 pos{rng_.range(area.x0, area.x1), 0.0f, rng_.range(area.z0, area.z1)};
        const float yaw = rng_.range(0.0f, 2.0f * kPi);
        const Vec3 esc{s, s, s};
        const Vec3 escMetros = esc * m->escala;
        const AABB tronco = translated(
            m->temCaixaColisao ? rotatedBox(m->colisaoMin, m->colisaoMax, escMetros, yaw)
                               : rotatedBox(m->min, m->max, escMetros, yaw),
            pos);
        if (overlapsAny(tronco, 5.5f)) continue;
        place(*id, PlacementKind::Vegetacao, pos, yaw, esc, b.distrito);
    }
    scatterLotProps(b, d, static_cast<int>(50.0f * d.densidadePropsLote));
}

void CityGenerator::scatterLotProps(const Block& b, const District& d, int tentativas) {
    if (d.propsLote.empty()) return;
    const RectXZ area = shrink(b.interior, 0.8f);
    for (int t = 0; t < tentativas; ++t) {
        const std::string* id = pick(d.propsLote);
        if (!id) break;
        const ModelDef* m = defs_.findModel(*id);
        if (!m) continue;
        const PlacementKind tipo = kindFor(m->categoria);
        const bool organico = tipo == PlacementKind::Vegetacao;
        const float s = organico ? rng_.range(0.75f, 1.3f) : 1.0f;
        const float yaw = organico ? rng_.range(0.0f, 2.0f * kPi)
                                   : static_cast<float>(rng_.rangeInt(0, 3)) * kPi * 0.5f;
        const Vec3 pos{rng_.range(area.x0, area.x1), 0.0f, rng_.range(area.z0, area.z1)};
        const Vec3 esc{s, s, s};
        const AABB caixa = translated(rotatedBox(m->min, m->max, esc * m->escala, yaw), pos);
        if (!fitsInside(caixa, area)) continue;
        const float margem = m->colisao ? 1.2f : 0.1f;
        if (overlapsAny(caixa, margem)) continue;
        const int idx = place(*id, tipo, pos, yaw, esc, b.distrito);
        // Contêineres empilhados na zona industrial.
        if (idx >= 0 && m->id.rfind("prop_container", 0) == 0 && rng_.chance(0.45f)) {
            const float alt = (m->max.y - m->min.y) * m->escala;
            const std::string outro = rng_.chance(0.5f) ? "prop_container_a" : "prop_container_b";
            place(defs_.findModel(outro) ? outro : *id, tipo, pos + Vec3{0.0f, alt, 0.0f},
                  yaw + (rng_.chance(0.3f) ? kPi : 0.0f), esc, b.distrito);
        }
    }
}

int CityGenerator::placeBuilding(const Lot& lot, const District& d, int distrito) {
    struct Candidato {
        const std::string* id;
        float peso;
        float escala;
    };
    const bool frenteEmZ = std::fabs(lot.frente.z) > 0.5f;
    const float lotLateral = frenteEmZ ? lot.area.width() : lot.area.depth();
    const float lotFundo = frenteEmZ ? lot.area.depth() : lot.area.width();
    const float yawFrente = yawFromDirection(lot.frente);

    std::vector<Candidato> candidatos;
    float total = 0.0f;
    for (const WeightedId& w : d.predios) {
        const ModelDef* m = defs_.findModel(w.id);
        if (!m) continue;
        const float yaw = yawFrente + m->frenteYaw;
        const AABB rb = rotatedBox(m->min, m->max, Vec3{1, 1, 1} * m->escala, yaw);
        const float larg = frenteEmZ ? rb.max.x - rb.min.x : rb.max.z - rb.min.z;
        const float fundo = frenteEmZ ? rb.max.z - rb.min.z : rb.max.x - rb.min.x;
        const float s = std::min({1.0f, (lotLateral - 1.0f) / larg, (lotFundo - 0.6f) / fundo});
        if (s < 0.7f) continue;
        const float altura = (m->max.y - m->min.y) * m->escala * s;
        if (altura > d.alturaMax * 1.25f || altura < d.alturaMin * 0.6f) continue;
        candidatos.push_back({&w.id, w.peso, s});
        total += w.peso;
    }
    if (candidatos.empty()) return -1;
    float r = rng_.range(0.0f, total);
    const Candidato* escolhido = &candidatos.back();
    for (const auto& c : candidatos) {
        r -= c.peso;
        if (r <= 0.0f) {
            escolhido = &c;
            break;
        }
    }

    const ModelDef* m = defs_.findModel(*escolhido->id);
    const float s = escolhido->escala;
    const float alturaBase = (m->max.y - m->min.y) * m->escala * s;
    float sy = s * rng_.range(0.9f, 1.2f);
    if (alturaBase * sy / s > d.alturaMax * 1.25f) sy = s;
    const Vec3 esc{s, sy, s};
    const float yaw = yawFrente + m->frenteYaw;
    const AABB rb = rotatedBox(m->min, m->max, esc * m->escala, yaw);

    constexpr float kRecuo = 0.4f;
    const Vec3 c = lot.area.center();
    Vec3 pos{c.x - (rb.min.x + rb.max.x) * 0.5f, 0.0f, c.z - (rb.min.z + rb.max.z) * 0.5f};
    if (lot.frente.z > 0.5f) pos.z = lot.area.z1 - kRecuo - rb.max.z;
    else if (lot.frente.z < -0.5f) pos.z = lot.area.z0 + kRecuo - rb.min.z;
    else if (lot.frente.x > 0.5f) pos.x = lot.area.x1 - kRecuo - rb.max.x;
    else pos.x = lot.area.x0 + kRecuo - rb.min.x;

    if (overlapsAny(translated(rb, pos), 0.2f)) return -1;
    const int idx = place(*escolhido->id, PlacementKind::Predio, pos, yaw, esc, distrito);
    if (idx >= 0) {
        const Placement copia = layout_.instancias[static_cast<size_t>(idx)];
        addSigns(copia, lot.frente, d, distrito);
    }
    return idx;
}

void CityGenerator::addSigns(const Placement& predio, const Vec3& frente, const District& d,
                             int distrito) {
    const SignDefs& def = d.letreiros;
    if (def.textos.empty() || d.neon.empty() || !rng_.chance(def.chance)) return;

    const AABB& box = predio.caixa;
    const float altura = box.max.y - box.min.y;
    const bool frenteEmZ = std::fabs(frente.z) > 0.5f;
    const Vec3 lateral = frenteEmZ ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
    const float largFachada = frenteEmZ ? box.max.x - box.min.x : box.max.z - box.min.z;
    Vec3 fachada = box.center();
    fachada.y = 0.0f;
    if (frente.z > 0.5f) fachada.z = box.max.z;
    else if (frente.z < -0.5f) fachada.z = box.min.z;
    else if (frente.x > 0.5f) fachada.x = box.max.x;
    else fachada.x = box.min.x;

    const int n = rng_.rangeInt(1, std::max(1, def.maxPorPredio));
    bool usouVertical = false;
    bool usouHorizontal = false;
    for (int k = 0; k < n; ++k) {
        NeonSign s;
        s.texto = def.textos[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(def.textos.size()) - 1))];
        s.cor = d.neon[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(d.neon.size()) - 1))];
        s.fase = rng_.range(0.0f, 2.0f * kPi);
        s.tremor = rng_.chance(0.15f) ? rng_.range(0.3f, 0.9f) : 0.0f;
        s.distrito = distrito;
        const int letras = utf8Length(s.texto);

        bool vertical = altura > 12.0f && d.lotes == LotStyle::Pequenos && rng_.chance(0.4f);
        if (usouVertical) vertical = false;
        if (usouHorizontal && !vertical) {
            if (altura <= 12.0f || usouVertical) break;
            vertical = true;
        }
        if (vertical) {
            s.vertical = true;
            s.largura = 1.8f;
            s.altura = clampf(0.95f * static_cast<float>(letras), 5.0f, std::min(14.0f, altura - 4.0f));
            const float yMax = std::min(def.alturaMax + 6.0f, altura - s.altura - 1.0f);
            const float y0 = rng_.range(def.alturaMin + 1.0f, std::max(def.alturaMin + 1.0f, yMax));
            const float lado = rng_.chance(0.5f) ? 1.0f : -1.0f;
            s.pos = fachada + lateral * (lado * (largFachada * 0.5f - 1.2f)) +
                    frente * (s.largura * 0.5f + 0.35f);
            s.pos.y = y0 + s.altura * 0.5f;
            s.normal = lateral;
            usouVertical = true;
        } else {
            s.largura = clampf(0.6f * static_cast<float>(letras) + 2.0f, 3.2f, largFachada * 0.9f);
            s.altura = clampf(s.largura * 0.22f, 1.2f, 2.4f);
            const float yMax = std::min(def.alturaMax, altura - s.altura - 0.6f);
            if (yMax < def.alturaMin) continue;
            const float y0 = rng_.range(def.alturaMin, yMax);
            const float folga = std::max(0.0f, (largFachada - s.largura) * 0.5f - 0.3f);
            s.pos = fachada + lateral * rng_.range(-folga, folga) + frente * 0.3f;
            s.pos.y = y0 + s.altura * 0.5f;
            s.normal = frente;
            usouHorizontal = true;
        }
        CityLight luz;
        luz.pos = s.pos + frente * 1.6f;
        luz.cor = s.cor;
        luz.raio = s.vertical ? 16.0f : 14.0f;
        luz.intensidade = 2.0f;
        luz.tremor = s.tremor;
        luz.fase = s.fase;
        layout_.luzes.push_back(luz);
        layout_.letreiros.push_back(std::move(s));
    }
}

void CityGenerator::fillSidewalks(const Block& b) {
    const District& d = layout_.distritos[static_cast<size_t>(b.distrito)];
    const CityConfig& cfg = defs_.mundo;
    const RectXZ& c = b.calcada;
    const float faixa = std::min(cfg.faixaEstacionamento, cfg.larguraRua * 0.3f);

    for (int lado = 0; lado < 4; ++lado) {
        const Vec3 n = kLados[lado];
        const bool emZ = lado < 2;
        const Vec3 t = emZ ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
        const float comprimento = emZ ? c.width() : c.depth();
        Vec3 canto;
        switch (lado) {
        case 0: canto = {c.x0, 0.0f, c.z1}; break;
        case 1: canto = {c.x0, 0.0f, c.z0}; break;
        case 2: canto = {c.x1, 0.0f, c.z0}; break;
        default: canto = {c.x0, 0.0f, c.z0}; break;
        }
        auto meioFio = [&](float s, float recuo) { return canto + t * s - n * recuo; };

        const int vizinho = neighborDistrict(b, lado);
        const bool divisa = vizinho >= 0 && vizinho != b.distrito;
        const District* dv = divisa ? &layout_.distritos[static_cast<size_t>(vizinho)] : nullptr;

        // Postes de luz.
        std::vector<float> postes;
        if (!d.poste.empty()) {
            const float util = comprimento - 10.0f;
            const int qtd = std::max(1, static_cast<int>(util / d.espacoPostes) + 1);
            const float passo = qtd > 1 ? util / static_cast<float>(qtd - 1) : 0.0f;
            for (int k = 0; k < qtd; ++k) {
                const float s = qtd > 1 ? 5.0f + passo * static_cast<float>(k) : comprimento * 0.5f;
                place(d.poste, PlacementKind::Poste, meioFio(s, 0.6f), yawFromDirection(n * -1.0f),
                      Vec3{1, 1, 1}, b.distrito);
                postes.push_back(s);
            }
        }
        // Semáforos em dois cantos opostos.
        if (d.semaforos && (lado == 0 || lado == 1)) {
            const float s = lado == 0 ? 1.4f : comprimento - 1.4f;
            place("prop_traffic_light", PlacementKind::Poste, meioFio(s, 0.6f),
                  yawFromDirection(lado == 0 ? t * -1.0f : t), Vec3{1, 1, 1}, b.distrito);
        }

        auto pertoDePoste = [&](float s, float dist) {
            for (float p : postes) {
                if (std::fabs(p - s) < dist) return true;
            }
            return false;
        };

        // Árvores de transição quando o vizinho é um bosque.
        if (dv && !dv->arvores.empty() && d.arvores.empty()) {
            const int vizIdx = vizinho;
            for (float s = 8.0f; s < comprimento - 8.0f; s += 9.0f) {
                if (pertoDePoste(s, 3.0f) || !rng_.chance(0.65f)) continue;
                const std::string* id = pick(dv->arvores);
                if (!id || *id == "tree_twisted_1") continue;
                const float e = rng_.range(0.55f, 0.75f);
                place(*id, PlacementKind::Vegetacao, meioFio(s, 1.3f), rng_.range(0.0f, 2.0f * kPi),
                      Vec3{e, e, e}, vizIdx);
            }
        }

        // Mobiliário urbano.
        for (float s = 4.0f; s < comprimento - 4.0f; s += 3.5f) {
            if (pertoDePoste(s, 2.0f) || !rng_.chance(d.densidadePropsCalcada * 0.4f)) continue;
            const bool mistura = dv && !dv->propsCalcada.empty() && rng_.chance(0.4f);
            const District& fonte = mistura ? *dv : d;
            const std::string* id = pick(fonte.propsCalcada);
            if (!id) continue;
            const ModelDef* m = defs_.findModel(*id);
            if (!m) continue;
            const PlacementKind tipo = kindFor(m->categoria);
            const bool planta = tipo == PlacementKind::Vegetacao;
            const float recuo = planta ? cfg.larguraCalcada - 1.0f : rng_.range(0.7f, 1.0f);
            const Vec3 pos = meioFio(s + rng_.range(-0.8f, 0.8f), recuo);
            const float yaw = yawFromDirection(rng_.chance(0.5f) ? n : n * -1.0f);
            const float e = planta ? rng_.range(0.6f, 0.9f) : 1.0f;
            const AABB caixa = translated(rotatedBox(m->min, m->max, Vec3{e, e, e} * m->escala, yaw), pos);
            if (!fitsInside(caixa, c) || overlapsAny(caixa, 0.4f)) continue;
            place(*id, tipo, pos, yaw, Vec3{e, e, e}, mistura ? vizinho : b.distrito);
        }

        // Carros estacionados na faixa junto ao meio-fio.
        if (!d.carros.empty()) {
            for (float s = 8.0f; s < comprimento - 8.0f; s += 7.0f) {
                if (!rng_.chance(d.chanceCarro)) continue;
                const std::string* id = pick(d.carros);
                if (!id) continue;
                const Vec3 pos = canto + t * (s + rng_.range(-0.5f, 0.5f)) + n * (faixa * 0.5f);
                place(*id, PlacementKind::Carro, pos, yawFromDirection(rng_.chance(0.5f) ? t : t * -1.0f),
                      Vec3{1, 1, 1}, b.distrito);
            }
        }
    }
}

void CityGenerator::addSkyline() {
    if (!defs_.mundo.anelHorizonte) return;
    // Prédios altos de qualquer distrito viram silhuetas além dos limites.
    std::vector<WeightedId> altos;
    for (const District& d : layout_.distritos) {
        for (const WeightedId& w : d.predios) {
            const ModelDef* m = defs_.findModel(w.id);
            if (m && (m->max.y - m->min.y) * m->escala >= 25.0f) altos.push_back(w);
        }
    }
    if (altos.empty()) return;
    blocoInicio_ = layout_.instancias.size();
    const AABB& L = layout_.limites;
    for (int anel = 0; anel < 2; ++anel) {
        const float afast = anel == 0 ? 28.0f : 62.0f;
        const RectXZ r{L.min.x - afast, L.min.z - afast, L.max.x + afast, L.max.z + afast};
        const float passos[2] = {r.width(), r.depth()};
        for (int lado = 0; lado < 4; ++lado) {
            const float comp = passos[lado < 2 ? 0 : 1];
            for (float s = 0.0f; s < comp; s += rng_.range(20.0f, 30.0f)) {
                Vec3 pos;
                switch (lado) {
                case 0: pos = {r.x0 + s, 0.0f, r.z1}; break;
                case 1: pos = {r.x1 - s, 0.0f, r.z0}; break;
                case 2: pos = {r.x1, 0.0f, r.z0 + s}; break;
                default: pos = {r.x0, 0.0f, r.z1 - s}; break;
                }
                pos.x += rng_.range(-6.0f, 6.0f);
                pos.z += rng_.range(-6.0f, 6.0f);
                const std::string* id = pick(altos);
                if (!id) continue;
                const float e = rng_.range(1.0f, 1.7f) + static_cast<float>(anel) * 0.4f;
                const float yaw = static_cast<float>(rng_.rangeInt(0, 3)) * kPi * 0.5f;
                const int idx = place(*id, PlacementKind::Horizonte, pos, yaw, Vec3{e, e, e},
                                      layout_.districtIndexAt(pos));
                (void)idx;
            }
        }
    }
}

} // namespace warlock
