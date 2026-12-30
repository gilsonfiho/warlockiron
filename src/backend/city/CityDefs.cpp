#include "city/CityDefs.hpp"

#include <algorithm>
#include <exception>

namespace warlock {
namespace {

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

Rgb readColor(const Json& j, const char* key, Rgb fallback) {
    if (!j.contains(key) || !j[key].is_string()) return fallback;
    Rgb c;
    return parseHexColor(j[key].get<std::string>(), c) ? c : fallback;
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

void setError(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

} // namespace

bool parseHexColor(const std::string& text, Rgb& out) {
    std::string s = text;
    if (!s.empty() && s[0] == '#') s = s.substr(1);
    if (s.size() != 6) return false;
    int v[6];
    for (int i = 0; i < 6; ++i) {
        v[i] = hexDigit(s[static_cast<size_t>(i)]);
        if (v[i] < 0) return false;
    }
    out.r = static_cast<uint8_t>(v[0] * 16 + v[1]);
    out.g = static_cast<uint8_t>(v[2] * 16 + v[3]);
    out.b = static_cast<uint8_t>(v[4] * 16 + v[5]);
    return true;
}

const District* CityDefs::findDistrict(const std::string& id) const {
    for (const auto& d : distritos) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

const ModelDef* CityDefs::findModel(const std::string& id) const {
    const auto it = modelos.find(id);
    return it == modelos.end() ? nullptr : &it->second;
}

bool CityDefs::loadDistricts(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadDistrictsJson(root, err);
}

bool CityDefs::loadModels(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadModelsJson(root, err);
}

bool CityDefs::loadWorld(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadWorldJson(root, err);
}

bool CityDefs::loadDistrictsJson(const Json& root, std::string* err) {
    try {
        std::vector<District> loaded;
        for (const Json& j : root.at("distritos")) {
            District d;
            d.id = j.at("id").get<std::string>();
            d.nome = j.value("nome", d.id);
            d.descricao = j.value("descricao", "");
            if (j.contains("paleta")) {
                const Json& p = j["paleta"];
                if (p.contains("neon")) {
                    for (const Json& c : p["neon"]) {
                        Rgb rgb;
                        if (c.is_string() && parseHexColor(c.get<std::string>(), rgb)) d.neon.push_back(rgb);
                    }
                }
                d.luzRua = readColor(p, "luz_rua", d.luzRua);
                d.vegetacao = readColor(p, "vegetacao", d.vegetacao);
            }
            if (d.neon.empty()) d.neon.push_back(Rgb{255, 43, 214});
            if (j.contains("chao")) {
                d.texQuarteirao = j["chao"].value("quarteirao", d.texQuarteirao);
                d.texCalcada = j["chao"].value("calcada", d.texCalcada);
            }
            const std::string lotes = j.value("lotes", "pequenos");
            d.lotes = lotes == "parque" ? LotStyle::Parque
                    : lotes == "medios" ? LotStyle::Medios
                                        : LotStyle::Pequenos;
            d.densidade = j.value("densidade", d.densidade);
            if (j.contains("altura") && j["altura"].is_array() && j["altura"].size() >= 2) {
                d.alturaMin = j["altura"][0].get<float>();
                d.alturaMax = j["altura"][1].get<float>();
            }
            d.predios = readWeighted(j, "predios");
            d.poste = j.value("poste", "");
            d.espacoPostes = std::max(6.0f, j.value("espaco_postes", d.espacoPostes));
            d.semaforos = j.value("semaforos", false);
            d.faixasPedestre = j.value("faixas_pedestre", false);
            d.propsCalcada = readWeighted(j, "props_calcada");
            d.densidadePropsCalcada = j.value("densidade_props_calcada", d.densidadePropsCalcada);
            d.propsLote = readWeighted(j, "props_lote");
            d.densidadePropsLote = j.value("densidade_props_lote", d.densidadePropsLote);
            d.arvores = readWeighted(j, "arvores");
            d.carros = readWeighted(j, "carros");
            d.chanceCarro = j.value("chance_carro", d.chanceCarro);
            if (j.contains("letreiros")) {
                const Json& l = j["letreiros"];
                d.letreiros.chance = l.value("chance", d.letreiros.chance);
                d.letreiros.maxPorPredio = l.value("max_por_predio", d.letreiros.maxPorPredio);
                if (l.contains("altura") && l["altura"].is_array() && l["altura"].size() >= 2) {
                    d.letreiros.alturaMin = l["altura"][0].get<float>();
                    d.letreiros.alturaMax = l["altura"][1].get<float>();
                }
                if (l.contains("textos")) {
                    for (const Json& t : l["textos"]) d.letreiros.textos.push_back(t.get<std::string>());
                }
            }
            loaded.push_back(std::move(d));
        }
        if (loaded.empty()) {
            setError(err, "distritos.json não tem distritos");
            return false;
        }
        distritos = std::move(loaded);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("distritos.json inválido: ") + e.what());
        return false;
    }
}

bool CityDefs::loadModelsJson(const Json& root, std::string* err) {
    try {
        std::map<std::string, ModelDef> loaded;
        for (auto it = root.at("modelos").begin(); it != root.at("modelos").end(); ++it) {
            const Json& j = it.value();
            ModelDef m;
            m.id = it.key();
            m.arquivo = j.at("arquivo").get<std::string>();
            m.categoria = j.value("categoria", "prop");
            m.escala = j.value("escala", 1.0f);
            m.min = readVec3(j.at("min"));
            m.max = readVec3(j.at("max"));
            m.colisao = j.value("colisao", true);
            if (j.contains("colisao_min") && j.contains("colisao_max")) {
                m.temCaixaColisao = true;
                m.colisaoMin = readVec3(j["colisao_min"]);
                m.colisaoMax = readVec3(j["colisao_max"]);
            }
            if (j.contains("colisao_telhado")) {
                m.telhado = j["colisao_telhado"].get<std::vector<std::array<float, 5>>>();
            }
            m.frenteYaw = j.value("frente_yaw", 0.0f) * kPi / 180.0f;
            if (j.contains("vidro")) m.vidro = j["vidro"].get<std::vector<int>>();
            if (j.contains("farois")) m.farois = j["farois"].get<std::vector<int>>();
            if (j.contains("lanternas")) m.lanternas = j["lanternas"].get<std::vector<int>>();
            if (j.contains("farol_ponto")) m.farolPonto.push_back(readVec3(j["farol_ponto"]));
            if (j.contains("lanterna_ponto")) m.lanternaPonto.push_back(readVec3(j["lanterna_ponto"]));
            if (j.contains("rodas")) {
                for (const Json& r : j["rodas"]) {
                    WheelDef w;
                    w.centro = readVec3(r.at("centro"));
                    w.raio = r.value("raio", w.raio);
                    w.malhas = r.at("malhas").get<std::vector<int>>();
                    w.esterca = r.value("esterca", false);
                    m.rodas.push_back(std::move(w));
                }
            }
            if (j.contains("luzes")) {
                for (const Json& l : j["luzes"]) m.luzes.push_back(readVec3(l));
            }
            loaded[m.id] = std::move(m);
        }
        modelos = std::move(loaded);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("modelos_cidade.json inválido: ") + e.what());
        return false;
    }
}

AmbienceDefs parseAmbience(const Json& a, const AmbienceDefs& base) {
    AmbienceDefs m = base;
    m.ceuTopo = readColor(a, "ceu_topo", m.ceuTopo);
    m.ceuHorizonte = readColor(a, "ceu_horizonte", m.ceuHorizonte);
    m.nevoa = readColor(a, "nevoa", m.nevoa);
    m.densidadeNevoa = a.value("densidade_nevoa", m.densidadeNevoa);
    m.luzAmbiente = readColor(a, "luz_ambiente", m.luzAmbiente);
    m.intensidadeAmbiente = a.value("intensidade_ambiente", m.intensidadeAmbiente);
    m.luzLua = readColor(a, "luz_lua", m.luzLua);
    m.intensidadeLua = a.value("intensidade_lua", m.intensidadeLua);
    m.chuva = a.value("chuva", m.chuva);
    m.molhado = a.value("molhado", m.molhado);
    m.texturaChao = a.value("textura_chao", m.texturaChao);
    m.brilhoNuvens = readColor(a, "brilho_nuvens", m.brilhoNuvens);
    m.brilhoNuvensAlfa = std::max(0, std::min(255, a.value("brilho_nuvens_alfa", m.brilhoNuvensAlfa)));
    m.estrelas = std::max(0, std::min(600, a.value("estrelas", m.estrelas)));
    if (a.contains("luas") && a["luas"].is_array()) {
        m.luas.clear();
        for (const Json& l : a["luas"]) {
            MoonDef lua;
            lua.azimute = l.value("azimute", lua.azimute);
            lua.elevacao = l.value("elevacao", lua.elevacao);
            lua.tamanho = std::max(1.0f, l.value("tamanho", lua.tamanho));
            lua.cor = readColor(l, "cor", lua.cor);
            m.luas.push_back(lua);
        }
    }
    return m;
}

bool CityDefs::loadWorldJson(const Json& root, std::string* err) {
    try {
        CityConfig c;
        c.seed = root.value("seed", c.seed);
        if (root.contains("cidade")) {
            const Json& j = root["cidade"];
            c.quarteiroesX = std::max(2, j.value("quarteiroes_x", c.quarteiroesX));
            c.quarteiroesZ = std::max(2, j.value("quarteiroes_z", c.quarteiroesZ));
            c.tamanhoQuarteirao = j.value("tamanho_quarteirao", c.tamanhoQuarteirao);
            c.larguraRua = j.value("largura_rua", c.larguraRua);
            c.larguraCalcada = j.value("largura_calcada", c.larguraCalcada);
            c.alturaCalcada = j.value("altura_calcada", c.alturaCalcada);
            c.faixaEstacionamento = j.value("faixa_estacionamento", c.faixaEstacionamento);
            if (j.contains("regioes_oeste_para_leste")) {
                c.regioes = j["regioes_oeste_para_leste"].get<std::vector<std::string>>();
            }
            if (j.contains("fracoes_regioes")) {
                c.fracoes = j["fracoes_regioes"].get<std::vector<float>>();
            }
            c.chanceBordaIrregular = j.value("chance_borda_irregular", c.chanceBordaIrregular);
            c.anelHorizonte = j.value("anel_horizonte", c.anelHorizonte);
        }
        if (root.contains("ambiente")) c.ambiente = parseAmbience(root["ambiente"], c.ambiente);
        const float minCell = c.larguraRua + 2.0f * c.larguraCalcada + 8.0f;
        if (c.tamanhoQuarteirao < minCell) c.tamanhoQuarteirao = minCell;
        mundo = std::move(c);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("mundo.json inválido: ") + e.what());
        return false;
    }
}

} // namespace warlock
