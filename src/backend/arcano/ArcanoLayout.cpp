#include "arcano/ArcanoLayout.hpp"

#include <algorithm>
#include <cmath>

#include "core/Random.hpp"

namespace warlock {
namespace {

const Rgb& pick(const std::vector<Rgb>& paleta, Random& rng) {
    return paleta[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(paleta.size()) - 1))];
}

// Cor complementar da paleta (outra cor, se houver).
const Rgb& pickOther(const std::vector<Rgb>& paleta, const Rgb& a, Random& rng) {
    for (int i = 0; i < 4; ++i) {
        const Rgb& c = pick(paleta, rng);
        if (!(c == a)) return c;
    }
    return paleta.front();
}

struct Ctx {
    const CityLayout& city;
    const ArcanoDefs& defs;
    ArcanoLayout out;
};

const ArcanoDistrict* arcanoOf(const Ctx& c, int distrito) {
    if (distrito < 0 || distrito >= static_cast<int>(c.city.distritos.size())) return nullptr;
    return c.defs.find(c.city.distritos[static_cast<size_t>(distrito)].id);
}

void addRunes(Ctx& c, Random& rng) {
    const float hCalcada = c.city.config.alturaCalcada;
    // Cruzamentos de ruas.
    for (const RectXZ& r : c.city.cruzamentos) {
        const Vec3 ctr = r.center();
        const int di = c.city.districtIndexAt(ctr);
        const ArcanoDistrict* a = arcanoOf(c, di);
        if (!a) continue;
        if (!rng.chance(a->cruzamentoChance)) continue;
        RuneCircle rc;
        const float maxR = std::min(r.width(), r.depth()) * 0.5f - 0.6f;
        rc.raio = std::min(rng.range(a->raioMin, a->raioMax), maxR);
        rc.pos = {ctr.x, 0.05f, ctr.z};
        rc.velocidade = rng.range(0.18f, 0.42f) * (rng.chance(0.5f) ? 1.0f : -1.0f);
        rc.cor = pick(a->paleta, rng);
        rc.cor2 = pickOther(a->paleta, rc.cor, rng);
        rc.fase = rng.range(0.0f, 6.28f);
        rc.variante = rng.rangeInt(0, 2);
        rc.distrito = di;
        c.out.runas.push_back(rc);
    }
    // Praças: círculos grandes em pátios e parques livres de colisão.
    for (size_t di = 0; di < c.city.distritos.size(); ++di) {
        const ArcanoDistrict* a = arcanoOf(c, static_cast<int>(di));
        if (!a || a->pracas <= 0) continue;
        std::vector<const Block*> blocos;
        for (const Block& b : c.city.quarteiroes) {
            if (b.distrito == static_cast<int>(di)) blocos.push_back(&b);
        }
        if (blocos.empty()) continue;
        int feitas = 0;
        for (int tent = 0; tent < 400 && feitas < a->pracas; ++tent) {
            const Block& b = *blocos[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(blocos.size()) - 1))];
            const float raio = rng.range(a->raioMin, a->raioMax * 1.2f);
            const RectXZ& in = b.interior;
            const Vec3 p{rng.range(in.x0 + raio, in.x1 - raio), 0.0f, rng.range(in.z0 + raio, in.z1 - raio)};
            if (in.width() < 2.0f * raio || in.depth() < 2.0f * raio) continue;
            if (!c.city.isFree(p, raio + 0.2f)) continue;
            bool perto = false;
            for (const RuneCircle& o : c.out.runas) {
                perto = perto || distanceXZ(o.pos, p) < o.raio + raio + 1.0f;
            }
            if (perto) continue;
            RuneCircle rc;
            rc.raio = raio;
            rc.pos = {p.x, hCalcada + 0.05f, p.z};
            rc.velocidade = rng.range(0.12f, 0.3f) * (rng.chance(0.5f) ? 1.0f : -1.0f);
            rc.cor = pick(a->paleta, rng);
            rc.cor2 = pickOther(a->paleta, rc.cor, rng);
            rc.fase = rng.range(0.0f, 6.28f);
            rc.variante = rng.rangeInt(0, 2);
            rc.distrito = static_cast<int>(di);
            c.out.runas.push_back(rc);
            ++feitas;
        }
    }
}

void addGlyphs(Ctx& c, Random& rng) {
    const int nGlifos = c.defs.glifosNoAtlas;
    // Ao lado dos letreiros neon.
    for (const NeonSign& s : c.city.letreiros) {
        const ArcanoDistrict* a = arcanoOf(c, s.distrito);
        if (!a || !rng.chance(a->glifosLetreiro)) continue;
        const Vec3 direita{s.normal.z, 0.0f, -s.normal.x};
        const float lado = rng.chance(0.5f) ? 1.0f : -1.0f;
        const float tam = rng.range(0.9f, 1.5f);
        FloatingGlyph g;
        const float desloc = s.largura * 0.5f + tam * 0.75f;
        g.pos = s.pos + direita * (lado * desloc) + s.normal * 0.25f;
        g.normal = s.normal;
        g.tamanho = tam;
        g.glifo = rng.rangeInt(0, nGlifos - 1);
        g.cor = pick(a->paleta, rng);
        g.fase = rng.range(0.0f, 6.28f);
        g.distrito = s.distrito;
        c.out.glifos.push_back(g);
    }
    // Soltos nas fachadas dos prédios, só onde a frente está livre.
    for (const Placement& p : c.city.instancias) {
        if (p.tipo != PlacementKind::Predio) continue;
        const ArcanoDistrict* a = arcanoOf(c, p.distrito);
        if (!a || !rng.chance(a->glifosFachada)) continue;
        const AABB& b = p.caixa;
        const float altTopo = std::min(b.max.y - 1.5f, 15.0f);
        if (altTopo < 4.0f) continue;
        static const Vec3 kNormais[4] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
        const Vec3 n = kNormais[rng.rangeInt(0, 3)];
        const float tam = rng.range(1.3f, 2.4f);
        const Vec3 ctr = b.center();
        const Vec3 ext = b.size() * 0.5f;
        Vec3 pos{};
        if (n.x != 0.0f) {
            pos = {ctr.x + n.x * (ext.x + 0.3f), 0.0f, ctr.z + rng.range(-ext.z, ext.z) * 0.7f};
        } else {
            pos = {ctr.x + rng.range(-ext.x, ext.x) * 0.7f, 0.0f, ctr.z + n.z * (ext.z + 0.3f)};
        }
        if (!c.city.isFree(pos + n * 1.2f, 0.4f)) continue;
        pos.y = rng.range(3.0f, altTopo);
        FloatingGlyph g;
        g.pos = pos;
        g.normal = n;
        g.tamanho = tam;
        g.glifo = rng.rangeInt(0, nGlifos - 1);
        g.cor = pick(a->paleta, rng);
        g.fase = rng.range(0.0f, 6.28f);
        g.distrito = p.distrito;
        c.out.glifos.push_back(g);
    }
}

void addCrystalsAndPortals(Ctx& c, Random& rng) {
    for (size_t di = 0; di < c.city.distritos.size(); ++di) {
        const ArcanoDistrict* a = arcanoOf(c, static_cast<int>(di));
        if (!a) continue;
        const std::string& id = c.city.distritos[di].id;
        int blocos = 0;
        for (const Block& b : c.city.quarteiroes) blocos += b.distrito == static_cast<int>(di) ? 1 : 0;

        const float esperado = a->cristaisPorQuarteirao * static_cast<float>(blocos);
        int n = static_cast<int>(esperado);
        if (rng.chance(esperado - static_cast<float>(n))) ++n;
        for (int i = 0; i < n; ++i) {
            Vec3 p = c.city.randomWalkablePoint(id, rng);
            Crystal k;
            k.escala = rng.range(0.9f, 1.6f);
            k.pos = {p.x, rng.range(a->cristalAlturaMin, a->cristalAlturaMax), p.z};
            k.giro = rng.range(0.5f, 1.2f) * (rng.chance(0.5f) ? 1.0f : -1.0f);
            k.cor = pick(a->paleta, rng);
            k.fase = rng.range(0.0f, 6.28f);
            k.distrito = static_cast<int>(di);
            c.out.cristais.push_back(k);
        }

        for (int i = 0; i < a->portais; ++i) {
            Portal po;
            po.raio = rng.range(1.5f, 2.0f);
            Vec3 p{};
            bool ok = false;
            for (int t = 0; t < 40 && !ok; ++t) {
                p = c.city.randomWalkablePoint(id, rng);
                ok = c.city.isFree(p, po.raio + 0.5f);
            }
            if (!ok) continue;
            po.pos = {p.x, po.raio + 0.25f, p.z};
            po.yaw = static_cast<float>(rng.rangeInt(0, 7)) * kPi * 0.25f;
            po.corA = pick(a->paleta, rng);
            po.corB = pickOther(a->paleta, po.corA, rng);
            po.fase = rng.range(0.0f, 6.28f);
            po.distrito = static_cast<int>(di);
            c.out.portais.push_back(po);
        }
    }
}

} // namespace

ArcanoLayout generateArcano(const CityLayout& city, const ArcanoDefs& defs, uint64_t seed) {
    Ctx c{city, defs, {}};
    if (!defs.ativo) return c.out;
    // Um fluxo de números por categoria: mexer num ajuste não embaralha os outros.
    {
        Random rng(seed ^ defs.seedExtra ^ 0x01u);
        addRunes(c, rng);
    }
    {
        Random rng(seed ^ defs.seedExtra ^ 0x02u);
        addGlyphs(c, rng);
    }
    {
        Random rng(seed ^ defs.seedExtra ^ 0x03u);
        addCrystalsAndPortals(c, rng);
    }
    return c.out;
}

} // namespace warlock
