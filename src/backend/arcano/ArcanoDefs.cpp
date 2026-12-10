#include "arcano/ArcanoDefs.hpp"

#include <algorithm>
#include <exception>

namespace warlock {
namespace {

// "roxo" (nome em "cores") ou "#rrggbb".
bool readNamedColor(const std::map<std::string, Rgb>& nomes, const Json& j, Rgb& out) {
    if (!j.is_string()) return false;
    const std::string s = j.get<std::string>();
    const auto it = nomes.find(s);
    if (it != nomes.end()) {
        out = it->second;
        return true;
    }
    return parseHexColor(s, out);
}

Rgb colorOr(const std::map<std::string, Rgb>& nomes, const Json& obj, const char* key, Rgb fallback) {
    Rgb c = fallback;
    if (obj.contains(key)) readNamedColor(nomes, obj[key], c);
    return c;
}

std::vector<Rgb> colorList(const std::map<std::string, Rgb>& nomes, const Json& obj, const char* key) {
    std::vector<Rgb> out;
    if (!obj.contains(key) || !obj[key].is_array()) return out;
    for (const Json& e : obj[key]) {
        Rgb c;
        if (readNamedColor(nomes, e, c)) out.push_back(c);
    }
    return out;
}

void range2(const Json& j, const char* key, float& lo, float& hi) {
    if (j.contains(key) && j[key].is_array() && j[key].size() >= 2) {
        lo = j[key][0].get<float>();
        hi = j[key][1].get<float>();
        if (hi < lo) std::swap(lo, hi);
    }
}

} // namespace

const ArcanoDistrict* ArcanoDefs::find(const std::string& distritoId) const {
    const auto it = distritos.find(distritoId);
    return it == distritos.end() ? nullptr : &it->second;
}

bool ArcanoDefs::auraFor(const std::string& racaId, const std::string& campoAura, Rgb& cor) const {
    if (campoAura == "nenhuma") return false;
    if (campoAura == "arcana") {
        cor = aura.corPadrao;
        return true;
    }
    const auto it = aura.racas.find(racaId);
    if (it == aura.racas.end()) return false;
    cor = it->second;
    return true;
}

bool ArcanoDefs::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool ArcanoDefs::loadFromJson(const Json& root, std::string* err) {
    try {
        ArcanoDefs d;
        d.ativo = root.value("ativo", d.ativo);
        d.seedExtra = root.value("seed_extra", d.seedExtra);
        d.glifosNoAtlas = std::clamp(root.value("glifos_no_atlas", d.glifosNoAtlas), 8, 32);
        if (root.contains("cores")) {
            for (auto it = root["cores"].begin(); it != root["cores"].end(); ++it) {
                Rgb c;
                if (it.value().is_string() && parseHexColor(it.value().get<std::string>(), c)) {
                    d.cores[it.key()] = c;
                }
            }
        }
        if (root.contains("distritos")) {
            for (auto it = root["distritos"].begin(); it != root["distritos"].end(); ++it) {
                const Json& j = it.value();
                ArcanoDistrict a;
                if (j.contains("runas_chao")) {
                    const Json& r = j["runas_chao"];
                    a.cruzamentoChance = r.value("cruzamento_chance", a.cruzamentoChance);
                    a.pracas = r.value("pracas", a.pracas);
                    range2(r, "raio", a.raioMin, a.raioMax);
                }
                if (j.contains("glifos")) {
                    a.glifosLetreiro = j["glifos"].value("por_letreiro", a.glifosLetreiro);
                    a.glifosFachada = j["glifos"].value("por_predio", a.glifosFachada);
                }
                if (j.contains("cristais")) {
                    a.cristaisPorQuarteirao = j["cristais"].value("por_quarteirao", a.cristaisPorQuarteirao);
                    range2(j["cristais"], "altura", a.cristalAlturaMin, a.cristalAlturaMax);
                }
                if (j.contains("portais")) a.portais = j["portais"].value("total", a.portais);
                if (j.contains("particulas")) {
                    a.vagalumes = j["particulas"].value("vagalumes", a.vagalumes);
                    a.poeira = j["particulas"].value("poeira", a.poeira);
                }
                a.paleta = colorList(d.cores, j, "paleta");
                if (a.paleta.empty()) a.paleta.push_back(Rgb{150, 90, 255});
                d.distritos[it.key()] = std::move(a);
            }
        }
        if (root.contains("aura")) {
            const Json& a = root["aura"];
            d.aura.corPadrao = colorOr(d.cores, a, "cor_padrao", d.aura.corPadrao);
            d.aura.raio = a.value("raio", d.aura.raio);
            d.aura.intensidade = a.value("intensidade", d.aura.intensidade);
            d.aura.distanciaMax = a.value("distancia_max", d.aura.distanciaMax);
            if (a.contains("racas")) {
                for (auto it = a["racas"].begin(); it != a["racas"].end(); ++it) {
                    Rgb c;
                    if (readNamedColor(d.cores, it.value(), c)) d.aura.racas[it.key()] = c;
                }
            }
        }
        if (root.contains("ceu") && root["ceu"].contains("aurora")) {
            const Json& a = root["ceu"]["aurora"];
            d.aurora.ativa = a.value("ativa", d.aurora.ativa);
            d.aurora.intensidade = a.value("intensidade", d.aurora.intensidade);
            d.aurora.velocidade = a.value("velocidade", d.aurora.velocidade);
            d.aurora.douradoHorizonte = a.value("dourado_horizonte", d.aurora.douradoHorizonte);
            d.aurora.cores = colorList(d.cores, a, "cores");
        }
        if (d.aurora.cores.empty()) {
            d.aurora.cores = {Rgb{140, 70, 255}, Rgb{60, 230, 255}, Rgb{255, 190, 80}};
        }
        if (root.contains("interacao")) {
            const Json& i = root["interacao"];
            d.interacao.raio = i.value("raio", d.interacao.raio);
            d.interacao.duracaoSurto = i.value("duracao_surto", d.interacao.duracaoSurto);
            d.interacao.particulas = i.value("particulas", d.interacao.particulas);
            d.interacao.fadeSaida = i.value("fade_saida", d.interacao.fadeSaida);
            d.interacao.cor = colorOr(d.cores, i, "cor", d.interacao.cor);
            d.interacao.cor2 = colorOr(d.cores, i, "cor2", d.interacao.cor2);
        }
        if (root.contains("desempenho")) {
            const Json& p = root["desempenho"];
            d.desempenho.distRunas = p.value("distancia_runas", d.desempenho.distRunas);
            d.desempenho.distGlifos = p.value("distancia_glifos", d.desempenho.distGlifos);
            d.desempenho.distCristais = p.value("distancia_cristais", d.desempenho.distCristais);
            d.desempenho.distPortais = p.value("distancia_portais", d.desempenho.distPortais);
            d.desempenho.maxLuzes = std::clamp(p.value("max_luzes", d.desempenho.maxLuzes), 0, 12);
            d.desempenho.maxParticulas = std::clamp(p.value("max_particulas", d.desempenho.maxParticulas), 64, 8000);
        }
        *this = std::move(d);
        return true;
    } catch (const std::exception& e) {
        if (err) *err = std::string("arcano.json inválido: ") + e.what();
        return false;
    }
}

} // namespace warlock
