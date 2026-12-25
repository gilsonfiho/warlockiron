#include "charclass/CharacterClass.hpp"

#include <algorithm>

namespace warlock {

std::vector<ItemQuantity> ClassDef::kitInicial(const std::string& racaId) const {
    std::vector<ItemQuantity> out;
    for (const std::string& chave : {std::string("padrao"), racaId}) {
        const auto it = kit.find(chave);
        if (it != kit.end()) out.insert(out.end(), it->second.begin(), it->second.end());
    }
    return out;
}

bool ClassDef::permiteRaca(const std::string& racaId) const {
    return std::find(racas.begin(), racas.end(), racaId) != racas.end();
}

float ClassDef::resistencia(const std::string& tipo) const {
    const auto it = resistencias.find(tipo);
    return it == resistencias.end() ? 0.0f : it->second;
}

bool ClassRegistry::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool ClassRegistry::loadFromJson(const Json& root, std::string* err) {
    auto falha = [&](const std::string& msg) {
        if (err) *err = "classes.json: " + msg;
        return false;
    };
    ClassRegistry d;
    try {
        if (root.contains("regras")) {
            d.crescimentoACada_ = std::max(0, root["regras"].value("crescimento_a_cada_niveis", 0));
        }
        for (const Json& j : root.at("classes")) {
            ClassDef c;
            c.id = j.at("id").get<std::string>();
            if (c.id.empty()) return falha("classe sem id");
            if (d.find(c.id)) return falha("classe duplicada: " + c.id);
            c.nome = j.value("nome", c.id);
            c.descricao = j.value("descricao", std::string());
            c.racas = j.at("racas").get<std::vector<std::string>>();
            const Json atributos = j.value("atributos", Json::object());
            for (const auto& [nome, v] : atributos.items()) {
                int* a = attributeByName(c.atributos, nome);
                if (!a) return falha("'" + c.id + "' com atributo inválido: " + nome);
                *a = v.get<int>();
            }
            c.vida = j.value("vida", c.vida);
            c.energia = j.value("energia", c.energia);
            c.velocidade = j.value("velocidade", c.velocidade);
            c.dano = j.value("dano", c.dano);
            if (c.velocidade <= 0.0f || c.dano <= 0.0f) return falha("'" + c.id + "' com velocidade ou dano que não é positivo");
            const Json resistencias = j.value("resistencias", Json::object());
            for (const auto& [tipo, v] : resistencias.items()) {
                if (tipo != "fisico" && tipo != "energia" && tipo != "arcano") {
                    return falha("'" + c.id + "' com resistência a tipo de dano inválido: " + tipo);
                }
                c.resistencias[tipo] = v.get<float>();
            }
            c.crescimento = j.value("crescimento", std::vector<std::string>{});
            for (const std::string& nome : c.crescimento) {
                if (!attributeByName(c.atributos, nome)) return falha("'" + c.id + "' com atributo inválido no crescimento: " + nome);
            }
            const Json kit = j.value("kit_inicial", Json::object());
            for (const auto& [chave, lista] : kit.items()) {
                if (chave != "padrao" && !c.permiteRaca(chave)) return falha("'" + c.id + "' com kit para raça que não a usa: " + chave);
                for (const Json& k : lista) {
                    c.kit[chave].push_back({k.at("item").get<std::string>(), std::max(1, k.value("qtd", 1))});
                }
            }
            d.classes_.push_back(std::move(c));
        }
        d.padrao_ = root.value("padrao", std::map<std::string, std::string>{});
    } catch (const std::exception& e) {
        return falha(e.what());
    }
    *this = std::move(d);
    return true;
}

bool ClassRegistry::validate(const RaceRegistry& racas, std::vector<std::string>* errors) const {
    bool ok = true;
    auto falta = [&](const std::string& msg) {
        ok = false;
        if (errors) errors->push_back("classes.json: " + msg);
    };
    for (const ClassDef& c : classes_) {
        for (const std::string& r : c.racas) {
            if (!racas.find(r)) falta("'" + c.id + "' aponta para raça inexistente: " + r);
        }
    }
    for (const auto& [raca, classe] : padrao_) {
        if (!racas.find(raca)) falta("padrão de raça inexistente: " + raca);
    }
    for (const RaceDef& r : racas.all()) {
        const auto it = padrao_.find(r.id);
        if (forRace(r.id).empty()) falta("raça sem nenhuma classe: " + r.id);
        else if (it == padrao_.end()) falta("raça sem classe padrão: " + r.id);
        else if (!findFor(r.id, it->second)) falta("classe padrão inválida para " + r.id + ": " + it->second);
    }
    return ok;
}

const ClassDef* ClassRegistry::find(const std::string& id) const {
    for (const ClassDef& c : classes_) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

std::vector<const ClassDef*> ClassRegistry::forRace(const std::string& racaId) const {
    std::vector<const ClassDef*> out;
    for (const ClassDef& c : classes_) {
        if (c.permiteRaca(racaId)) out.push_back(&c);
    }
    return out;
}

const ClassDef* ClassRegistry::findFor(const std::string& racaId, const std::string& classeId) const {
    const ClassDef* c = find(classeId);
    return c && c->permiteRaca(racaId) ? c : nullptr;
}

const ClassDef* ClassRegistry::defaultFor(const std::string& racaId) const {
    const auto it = padrao_.find(racaId);
    if (it != padrao_.end()) {
        if (const ClassDef* c = findFor(racaId, it->second)) return c;
    }
    const auto lista = forRace(racaId);
    return lista.empty() ? nullptr : lista.front();
}

Attributes ClassRegistry::attributesAt(const ClassDef* classe, int nivel) const {
    if (!classe) return Attributes{0, 0, 0, 0, 0, 0};
    Attributes a = classe->atributos;
    if (crescimentoACada_ > 0 && !classe->crescimento.empty()) {
        const int ganhos = std::max(0, nivel) / crescimentoACada_;
        for (int i = 0; i < ganhos; ++i) {
            ++*attributeByName(a, classe->crescimento[static_cast<size_t>(i) % classe->crescimento.size()]);
        }
    }
    return a;
}

} // namespace warlock
