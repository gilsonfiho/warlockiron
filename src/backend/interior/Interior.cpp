#include "interior/Interior.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace warlock {
namespace {

// As salas ficam em fila, bem além do horizonte da cidade e longe da câmara do chefe (600, 600).
constexpr float kSalaX = 600.0f;
constexpr float kSalaPasso = 80.0f;
constexpr float kSalaMax = 50.0f;
constexpr float kParede = 1.0f;        // espessura do collider
constexpr float kBalcaoFundo = 0.8f;
constexpr float kBalcaoAltura = 1.05f;
constexpr float kAtrasDoBalcao = 0.95f;
constexpr float kDegrau = 1.3f;        // m da fachada até onde se surge

float graus(const Json& j) { return j.value("direcao_graus", 0.0f) * kPi / 180.0f; }

Rgb cor(const Json& j, const char* chave, Rgb padrao) {
    if (!j.contains(chave)) return padrao;
    Rgb c;
    if (!parseHexColor(j[chave].get<std::string>(), c)) throw std::runtime_error(std::string("cor inválida em ") + chave);
    return c;
}

// Caixa centrada girada em torno de Y, já alinhada aos eixos.
AABB caixaGirada(const Vec3& mn, const Vec3& mx, float yaw, const Vec3& pos) {
    const Vec3 f = directionFromYaw(yaw);
    AABB b{{1e30f, pos.y + mn.y, 1e30f}, {-1e30f, pos.y + mx.y, -1e30f}};
    for (int i = 0; i < 4; ++i) {
        const float x = (i & 1) ? mx.x : mn.x;
        const float z = (i & 2) ? mx.z : mn.z;
        const float wx = pos.x + x * f.z + z * f.x;
        const float wz = pos.z - x * f.x + z * f.z;
        b.min.x = std::min(b.min.x, wx);
        b.max.x = std::max(b.max.x, wx);
        b.min.z = std::min(b.min.z, wz);
        b.max.z = std::max(b.max.z, wz);
    }
    return b;
}

bool toca(const Vec3& p, float r, const AABB& b) {
    const float dx = p.x - clampf(p.x, b.min.x, b.max.x);
    const float dz = p.z - clampf(p.z, b.min.z, b.max.z);
    return dx * dx + dz * dz < r * r;
}

InteriorDef parse(const Json& j, const CityDefs& catalogo) {
    InteriorDef d;
    d.id = j.at("id").get<std::string>();
    d.nome = j.at("nome").get<std::string>();
    d.promptEntrar = j.value("prompt", "Entrar: " + d.nome);
    const Json& f = j.at("fachada");
    d.mundo = f.value("mundo", d.mundo);
    d.distrito = f.value("distrito", "");
    d.modelos = f.at("modelos").get<std::vector<std::string>>();
    d.letreiro = f.value("letreiro", d.nome);
    d.cor = cor(f, "cor", d.cor);

    const Json& s = j.at("sala");
    d.largura = s.at("tamanho").at(0).get<float>();
    d.profundidade = s.at("tamanho").at(1).get<float>();
    d.altura = s.value("altura", d.altura);
    if (d.largura < 6.0f || d.profundidade < 6.0f || d.largura > kSalaMax || d.profundidade > kSalaMax) {
        throw std::runtime_error("sala.tamanho fora de 6 a 50 m");
    }
    if (d.altura < 4.0f) throw std::runtime_error("sala.altura abaixo de 4 m (a cabeça bate no teto ao pular)");
    d.texPiso = s.value("piso", "square_concrete_pavers");
    d.texParede = s.value("parede", "concrete_panels");
    d.texTeto = s.value("teto", "metal_plate");
    d.corPiso = cor(s, "cor_piso", d.corPiso);
    d.corParede = cor(s, "cor_parede", d.corParede);
    d.corTeto = cor(s, "cor_teto", d.corTeto);

    AmbienceDefs base;  // sem chuva, sem lua e quase sem névoa
    base.chuva = base.molhado = base.intensidadeLua = 0.0f;
    base.densidadeNevoa = 0.002f;
    base.intensidadeAmbiente = 0.9f;
    d.ambiente = parseAmbience(j.value("ambiente", Json::object()), base);

    auto modelo = [&](const std::string& id) {
        if (!catalogo.findModel(id)) throw std::runtime_error("modelo inexistente: " + id);
        return id;
    };
    for (const std::string& m : d.modelos) modelo(m);
    // Tudo precisa caber na sala; as posições erradas são o engano mais fácil de cometer no JSON.
    auto dentro = [&](const Vec3& p, const std::string& oque) {
        if (std::fabs(p.x) > d.largura * 0.5f || std::fabs(p.z) > d.profundidade * 0.5f || p.y < 0.0f || p.y > d.altura) {
            throw std::runtime_error(oque + " fora da sala");
        }
        return p;
    };
    for (const Json& e : j.value("luzes", Json::array())) {
        CityLight l;
        l.pos = dentro(readVec3(e.at("pos")), "luz");
        l.cor = cor(e, "cor", {255, 240, 220});
        l.raio = e.value("raio", 10.0f);
        l.intensidade = e.value("intensidade", 1.0f);
        l.tremor = e.value("tremor", 0.0f);
        l.fase = static_cast<float>(d.luzes.size()) * 1.7f;
        d.luzes.push_back(l);
    }
    for (const Json& e : j.value("blocos", Json::array())) {
        InteriorBlock b;
        b.pos = dentro(readVec3(e.at("pos")), "bloco");
        b.tamanho = readVec3(e.at("tamanho"));
        b.cor = cor(e, "cor", b.cor);
        b.brilho = e.value("brilho", 0.0f);
        b.colide = e.value("colide", true);
        d.blocos.push_back(b);
    }
    for (const Json& e : j.value("moveis", Json::array())) {
        InteriorProp p;
        p.modelo = modelo(e.at("modelo").get<std::string>());
        p.pos = dentro(readVec3(e.at("pos")), "móvel " + p.modelo);
        p.yaw = graus(e);
        p.colide = e.value("colide", true);
        d.moveis.push_back(p);
    }
    for (const Json& e : j.value("letreiros", Json::array())) {
        InteriorSign l;
        l.texto = e.at("texto").get<std::string>();
        l.pos = dentro(readVec3(e.at("pos")), "letreiro");
        l.yaw = graus(e);
        l.largura = e.value("largura", l.largura);
        l.altura = e.value("altura", l.altura);
        l.cor = cor(e, "cor", d.cor);
        d.letreiros.push_back(l);
    }
    std::set<std::string> ids;
    auto unico = [&](const std::string& id) {
        if (id.empty() || !ids.insert(id).second) throw std::runtime_error("balcão ou ponto sem id ou repetido: " + id);
        return id;
    };
    for (const Json& e : j.value("balcoes", Json::array())) {
        InteriorCounter b;
        b.id = unico(e.at("id").get<std::string>());
        b.nome = e.value("nome", b.id);
        b.pos = dentro(readVec3(e.at("pos")), "balcão " + b.id);
        b.yaw = graus(e);
        b.largura = e.value("largura", b.largura);
        b.cor = cor(e, "cor", d.cor);
        d.balcoes.push_back(b);
    }
    for (const Json& e : j.value("pontos", Json::array())) {
        d.pontos.push_back({unico(e.at("id").get<std::string>()), dentro(readVec3(e.at("pos")), "ponto"), graus(e)});
    }
    return d;
}

} // namespace

bool InteriorDatabase::loadFromJson(const Json& root, const CityDefs& catalogo, std::string* err) {
    std::vector<InteriorDef> lista;
    std::string atual = "?";
    try {
        const Json porta = root.value("porta", Json::object());
        alcance_ = porta.value("alcance", alcance_);
        textos_.sair = porta.value("prompt_sair", textos_.sair);
        for (const Json& j : root.at("interiores")) {
            atual = j.value("id", std::string("?"));
            InteriorDef d = parse(j, catalogo);
            for (const InteriorDef& o : lista) {
                if (o.id == d.id) throw std::runtime_error("id repetido");
            }
            lista.push_back(std::move(d));
        }
    } catch (const std::exception& e) {
        if (err) *err = "interiores.json inválido (interior '" + atual + "'): " + e.what();
        return false;
    }
    defs_ = std::move(lista);
    return true;
}

const InteriorDef* InteriorDatabase::find(const std::string& id) const {
    for (const InteriorDef& d : defs_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

AABB InteriorSite::sala() const {
    const float x = def->largura * 0.5f;
    const float z = def->profundidade * 0.5f;
    return {centro + Vec3{-x, 0.0f, -z}, centro + Vec3{x, def->altura, z}};
}

std::vector<InteriorSite> placeInteriors(const InteriorDatabase& db, const std::string& mundo, const CityLayout& cidade,
                                         const CityDefs& catalogo, const std::vector<InteriorAvoid>& evitar,
                                         std::vector<std::string>* avisos) {
    std::vector<InteriorSite> out;
    std::set<int> usados;
    const Vec3 partida = cidade.spawnPoint();
    // Porta no meio da face que olha para a rua. false = degrau ocupado.
    auto tenta = [&](const Placement& p, InteriorSite& s) {
        const ModelDef* m = catalogo.findModel(p.modelo);
        if (!m) return false;
        const Vec3 f = directionFromYaw(p.yaw - m->frenteYaw);
        s.normal = std::fabs(f.x) > std::fabs(f.z) ? Vec3{f.x > 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f}
                                                   : Vec3{0.0f, 0.0f, f.z > 0.0f ? 1.0f : -1.0f};
        const AABB& b = p.colide ? p.colisao : p.caixa;
        s.porta = b.center();
        if (s.normal.x != 0.0f) s.porta.x = s.normal.x > 0.0f ? b.max.x : b.min.x;
        else s.porta.z = s.normal.z > 0.0f ? b.max.z : b.min.z;
        s.porta.y = cidade.config.alturaCalcada;
        s.degrau = s.porta + s.normal * kDegrau;
        if (!cidade.isFree(s.degrau, 0.7f) || cidade.blockAt(s.degrau) < 0) return false;
        for (const InteriorAvoid& e : evitar) {
            if (distanceXZ(e.pos, s.degrau) < e.raio) return false;
        }
        return true;
    };
    for (size_t k = 0; k < db.all().size(); ++k) {
        const InteriorDef& def = db.all()[k];
        if (def.mundo != mundo) continue;
        InteriorSite melhor;
        float dist = 1e30f;
        // Primeiro no distrito pedido; se nenhum prédio servir, em qualquer um.
        for (int passada = 0; passada < 2 && melhor.predio < 0; ++passada) {
            const int d = passada == 0 ? cidade.districtIndex(def.distrito) : -1;
            for (size_t i = 0; i < cidade.instancias.size(); ++i) {
                const Placement& p = cidade.instancias[i];
                if (p.tipo != PlacementKind::Predio || (d >= 0 && p.distrito != d) || usados.count(static_cast<int>(i))) continue;
                if (std::find(def.modelos.begin(), def.modelos.end(), p.modelo) == def.modelos.end()) continue;
                InteriorSite s;
                if (!tenta(p, s)) continue;
                const float ds = distanceXZ(s.degrau, partida);
                if (ds >= dist) continue;
                dist = ds;
                melhor = s;
                melhor.predio = static_cast<int>(i);
            }
        }
        if (melhor.predio < 0) {
            if (avisos) avisos->push_back("interior '" + def.id + "': nenhum prédio com a porta livre");
            continue;
        }
        usados.insert(melhor.predio);
        melhor.def = &def;
        melhor.centro = {kSalaX, 0.0f, kSalaPasso * static_cast<float>(k) - 200.0f};
        out.push_back(melhor);
    }
    return out;
}

std::vector<AABB> interiorColliders(const InteriorSite& s, const CityDefs& catalogo) {
    const InteriorDef& d = *s.def;
    const AABB a = s.sala();
    const float topo = a.max.y + kParede;
    std::vector<AABB> out;
    out.push_back({{a.min.x - kParede, 0.0f, a.min.z - kParede}, {a.max.x + kParede, topo, a.min.z}});
    out.push_back({{a.min.x - kParede, 0.0f, a.max.z}, {a.max.x + kParede, topo, a.max.z + kParede}});
    out.push_back({{a.min.x - kParede, 0.0f, a.min.z}, {a.min.x, topo, a.max.z}});
    out.push_back({{a.max.x, 0.0f, a.min.z}, {a.max.x + kParede, topo, a.max.z}});
    out.push_back({{a.min.x, a.max.y, a.min.z}, {a.max.x, topo, a.max.z}});  // teto: segura a câmera
    for (const InteriorBlock& b : d.blocos) {
        if (!b.colide) continue;
        const Vec3 p = s.toWorld(b.pos);
        const Vec3 m{b.tamanho.x * 0.5f, 0.0f, b.tamanho.z * 0.5f};
        out.push_back({p - m, p + m + Vec3{0.0f, b.tamanho.y, 0.0f}});
    }
    for (const InteriorProp& m : d.moveis) {
        const ModelDef* def = catalogo.findModel(m.modelo);
        if (!def || !m.colide || !def->colisao) continue;
        const Vec3 mn = (def->temCaixaColisao ? def->colisaoMin : def->min) * def->escala;
        const Vec3 mx = (def->temCaixaColisao ? def->colisaoMax : def->max) * def->escala;
        out.push_back(caixaGirada(mn, mx, m.yaw + def->frenteYaw, s.toWorld(m.pos)));
    }
    for (const InteriorCounter& b : d.balcoes) {
        const Vec3 m{b.largura * 0.5f, 0.0f, kBalcaoFundo * 0.5f};
        out.push_back(caixaGirada(m * -1.0f, m + Vec3{0.0f, kBalcaoAltura, 0.0f}, b.yaw, s.toWorld(b.pos)));
    }
    // Moldura da porta, que sai um pouco da fachada.
    out.push_back(caixaGirada({-1.7f, 0.0f, -0.5f}, {1.7f, 3.5f, 0.3f}, yawFromDirection(s.normal), s.porta));
    return out;
}

int interiorAt(const std::vector<InteriorSite>& sites, const Vec3& p) {
    for (size_t i = 0; i < sites.size(); ++i) {
        if (sites[i].sala().containsXZ(p)) return static_cast<int>(i);
    }
    return -1;
}

int interiorIndex(const std::vector<InteriorSite>& sites, const std::string& id) {
    for (size_t i = 0; i < sites.size(); ++i) {
        if (sites[i].def->id == id) return static_cast<int>(i);
    }
    return -1;
}

bool interiorSpot(const InteriorSite& s, const std::string& ponto, Vec3& pos, float& yaw) {
    for (const InteriorCounter& b : s.def->balcoes) {
        if (b.id != ponto) continue;
        pos = s.toWorld(b.pos - directionFromYaw(b.yaw) * kAtrasDoBalcao);
        yaw = b.yaw;
        return true;
    }
    for (const InteriorSpot& p : s.def->pontos) {
        if (p.id != ponto) continue;
        pos = s.toWorld(p.pos);
        yaw = p.yaw;
        return true;
    }
    return false;
}

Json interiorToJson(const InteriorSite& s, const Vec3& pos, float yaw) {
    return Json{{"id", s.def->id}, {"posicao", writeVec3(pos - s.centro)}, {"yaw", yaw}};
}

int interiorFromJson(const Json& j, const std::vector<InteriorSite>& sites, const CityDefs& catalogo, Vec3& pos, float& yaw) {
    if (!j.is_object() || !j.contains("id") || !j["id"].is_string()) return -1;
    const int i = interiorIndex(sites, j["id"].get<std::string>());
    if (i < 0) return -1;
    const InteriorSite& s = sites[static_cast<size_t>(i)];
    pos = s.entrada();
    yaw = 0.0f;
    if (!j.contains("posicao") || !j["posicao"].is_array() || j["posicao"].size() != 3) return i;
    for (const Json& v : j["posicao"]) {
        if (!v.is_number()) return i;
    }
    const Vec3 p = s.toWorld(readVec3(j["posicao"]));
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) || !s.sala().containsXZ(p) || p.y < 0.0f ||
        p.y > s.def->altura) {
        return i;
    }
    for (const AABB& c : interiorColliders(s, catalogo)) {
        if (p.y < c.max.y - 0.05f && p.y + 1.0f > c.min.y && toca(p, 0.25f, c)) return i;  // em cima do balcão vale
    }
    pos = p;
    if (j.contains("yaw") && j["yaw"].is_number()) yaw = j["yaw"].get<float>();
    return i;
}

} // namespace warlock
