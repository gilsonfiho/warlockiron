#include "race/Race.hpp"

#include <algorithm>

namespace warlock {

int* attributeByName(Attributes& a, const std::string& nome) {
    if (nome == "forca") return &a.forca;
    if (nome == "agilidade") return &a.agilidade;
    if (nome == "intelecto") return &a.intelecto;
    if (nome == "vigor") return &a.vigor;
    if (nome == "tecnologia") return &a.tecnologia;
    if (nome == "magia") return &a.magia;
    return nullptr;
}

int attributeValue(const Attributes& a, const std::string& nome) {
    Attributes c = a;
    const int* v = attributeByName(c, nome);
    return v ? *v : 0;
}

const std::vector<std::string>& attributeNames() {
    static const std::vector<std::string> nomes = {"forca", "agilidade", "intelecto", "vigor", "tecnologia", "magia"};
    return nomes;
}

float RaceCombat::resistencia(const std::string& tipo) const {
    const auto it = resistencias.find(tipo);
    return it == resistencias.end() ? 0.0f : it->second;
}

DerivedStats computeStats(const RaceDef& race) {
    const Attributes& a = race.atributos;
    DerivedStats s;
    s.vidaMax = race.vidaBase + static_cast<float>(a.vigor) * 6.0f + static_cast<float>(a.forca) * 2.0f;
    s.energiaMax = race.energiaBase +
                   static_cast<float>(a.intelecto + a.tecnologia + a.magia) * 2.0f;
    s.velocidade = race.velocidade * (1.0f + static_cast<float>(a.agilidade - 5) * 0.03f);
    s.forcaPulo = race.forcaPulo * (1.0f + static_cast<float>(a.agilidade - 5) * 0.02f);
    s.raio = 0.30f * race.corpo.largura * std::max(0.8f, race.corpo.altura / 1.8f);
    return s;
}

bool RaceRegistry::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool RaceRegistry::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<RaceDef> loaded;
        for (const Json& j : root.at("racas")) {
            RaceDef r;
            r.id = j.at("id").get<std::string>();
            r.nome = j.value("nome", r.id);
            r.descricao = j.value("descricao", "");
            r.sintetico = j.value("sintetico", false);
            r.vidaBase = j.value("vida_base", r.vidaBase);
            r.energiaBase = j.value("energia_base", r.energiaBase);
            r.velocidade = j.value("velocidade", r.velocidade);
            r.forcaPulo = j.value("forca_pulo", r.forcaPulo);
            r.faccaoPadrao = j.value("faccao_padrao", "");
            r.modelo = j.value("modelo", "");
            if (j.contains("atributos")) {
                const Json& a = j["atributos"];
                r.atributos.forca = a.value("forca", 5);
                r.atributos.agilidade = a.value("agilidade", 5);
                r.atributos.intelecto = a.value("intelecto", 5);
                r.atributos.vigor = a.value("vigor", 5);
                r.atributos.tecnologia = a.value("tecnologia", 5);
                r.atributos.magia = a.value("magia", 5);
            }
            if (j.contains("corpo")) {
                const Json& c = j["corpo"];
                r.corpo.altura = c.value("altura", r.corpo.altura);
                r.corpo.largura = c.value("largura", r.corpo.largura);
                r.corpo.cabeca = c.value("cabeca", r.corpo.cabeca);
                r.corpo.tronco = c.value("tronco", r.corpo.tronco);
                r.corpo.bracos = c.value("bracos", r.corpo.bracos);
                r.corpo.pernas = c.value("pernas", r.corpo.pernas);
            }
            if (j.contains("cor") && j["cor"].is_array() && j["cor"].size() >= 3) {
                for (int i = 0; i < 3; ++i) r.cor[i] = static_cast<uint8_t>(j["cor"][i].get<int>());
            }
            if (j.contains("visual")) {
                const Json& v = j["visual"];
                r.visual.escala = v.value("escala", r.visual.escala);
                r.visual.largura = v.value("largura", r.visual.largura);
                r.visual.holografico = v.value("holografico", false);
            }
            if (j.contains("tinta") && j["tinta"].is_array() && j["tinta"].size() >= 3) {
                r.visual.temTinta = true;
                for (int i = 0; i < 3; ++i) {
                    r.visual.tinta[i] = static_cast<uint8_t>(j["tinta"][i].get<int>());
                }
            }
            if (j.contains("anim")) {
                const Json& a = j["anim"];
                r.visual.anim.parado = a.value("parado", "");
                r.visual.anim.andar = a.value("andar", "");
                r.visual.anim.correr = a.value("correr", "");
                r.visual.anim.pular = a.value("pular", "");
                r.visual.anim.pularInicio = a.value("pular_inicio", "");
                r.visual.anim.atacar = a.value("atacar", "");
                r.visual.anim.dano = a.value("dano", "");
                r.visual.anim.morrer = a.value("morrer", "");
            }
            if (j.contains("combate")) {
                const Json& c = j["combate"];
                r.combate.arma = c.value("arma", r.combate.arma);
                r.combate.dano = c.value("dano", r.combate.dano);
                if (c.contains("resistencias")) {
                    for (const auto& [tipo, v] : c["resistencias"].items()) {
                        r.combate.resistencias[tipo] = v.get<float>();
                    }
                }
            }
            if (std::any_of(loaded.begin(), loaded.end(),
                            [&](const RaceDef& o) { return o.id == r.id; })) {
                if (err) *err = "raça duplicada: " + r.id;
                return false;
            }
            loaded.push_back(std::move(r));
        }
        races_ = std::move(loaded);
    } catch (const std::exception& e) {
        if (err) *err = std::string("racas.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const RaceDef* RaceRegistry::find(const std::string& id) const {
    for (const auto& r : races_) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

} // namespace warlock
