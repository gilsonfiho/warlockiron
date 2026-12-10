#include "lore/Lore.hpp"

#include <stdexcept>


namespace warlock {

namespace {
bool ladoValido(const std::string& l) { return l == "tecnologico" || l == "arcano" || l == "hibrido"; }

std::string lado(const Json& j) {
    std::string l = j.value("lado", "hibrido");
    if (!ladoValido(l)) throw std::runtime_error("lado inválido: " + l);
    return l;
}
} // namespace

const char* loreSideName(const std::string& l) {
    if (l == "tecnologico") return "Tecnológico";
    if (l == "arcano") return "Arcano";
    return "Híbrido";
}

std::string loreYearLabel(int ano) {
    if (ano == 0) return "Ano zero";
    if (ano < 0) return std::to_string(-ano) + (ano == -1 ? " ano" : " anos") + " antes da Convergência";
    return "Ano " + std::to_string(ano) + " depois da Convergência";
}

bool LoreDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool LoreDatabase::loadFromJson(const Json& root, std::string* err) {
    try {
        std::string cidade;
        std::vector<LoreWorld> mundos;
        std::vector<LoreEvent> eventos;
        std::vector<LoreEntry> out;

        const Json& m = root.at("metropole");
        cidade = m.at("nome").get<std::string>();
        out.push_back(LoreEntry{"metropole", LoreRef::Nenhuma, {}, cidade, "A metrópole", "hibrido",
                                m.at("resumo").get<std::string>(), {}});

        for (const Json& j : root.at("mundos")) {
            LoreWorld w{j.at("id").get<std::string>(), j.at("nome").get<std::string>(), lado(j), j.value("era", "")};
            LoreEntry e;
            e.id = "mundo_" + w.id;
            e.nome = w.nome;
            e.lado = w.lado;
            e.subtitulo = std::string("Mundo ") + (w.lado == "arcano" ? "arcano" : "tecnológico");
            e.texto = j.at("identidade").get<std::string>();
            if (!w.era.empty()) e.detalhes.emplace_back("Era", w.era);
            e.detalhes.emplace_back("Perdeu", j.value("perdeu", ""));
            e.detalhes.emplace_back("Ganhou", j.value("ganhou", ""));
            mundos.push_back(std::move(w));
            out.push_back(std::move(e));
        }

        const Json& c = root.at("convergencia");
        {
            LoreEntry e;
            e.id = "convergencia";
            e.nome = c.at("nome").get<std::string>();
            e.lado = "hibrido";
            e.subtitulo.clear();
            e.texto = c.at("resumo").get<std::string>();
            for (const Json& v : c.value("versoes", Json::array())) {
                const std::string l = lado(v);
                std::string quem = loreSideName(l);
                for (const LoreWorld& w : mundos) {
                    if (w.lado == l) quem = w.nome;
                }
                e.detalhes.emplace_back("Segundo " + quem, v.at("texto").get<std::string>());
            }
            out.push_back(std::move(e));
        }

        int presente = 0;
        for (const Json& j : root.at("linha_do_tempo")) {
            LoreEvent ev{j.at("ano").get<int>(), j.at("titulo").get<std::string>()};
            if (j.value("periodo", "") == "presente") presente = ev.ano;
            LoreEntry e;
            e.id = "tempo_" + std::to_string(eventos.size());
            e.nome = ev.titulo;
            e.lado = "hibrido";
            e.subtitulo = loreYearLabel(ev.ano);
            e.texto = j.at("texto").get<std::string>();
            eventos.push_back(std::move(ev));
            out.push_back(std::move(e));
        }
        // Subtítulo da Convergência: distância até o presente.
        for (LoreEntry& e : out) {
            if (e.id == "convergencia") e.subtitulo = "Há " + std::to_string(presente) + " anos";
        }

        auto refs = [&](const char* chave, const char* campo, LoreRef ref, const char* prefixo, const char* sub) {
            for (const Json& j : root.at(chave)) {
                LoreEntry e;
                e.ref = ref;
                e.refId = j.at(campo).get<std::string>();
                e.id = std::string(prefixo) + e.refId;
                e.lado = lado(j);
                e.subtitulo = std::string(sub) + " · " + loreSideName(e.lado);
                if (j.contains("origem")) {
                    e.texto = j.at("origem").get<std::string>();
                    e.detalhes.emplace_back("Hoje", j.value("adaptacao", ""));
                } else {
                    e.texto = j.at("leitura").get<std::string>();
                }
                out.push_back(std::move(e));
            }
        };
        refs("racas", "raca", LoreRef::Raca, "raca_", "Raça");
        refs("faccoes", "faccao", LoreRef::Faccao, "faccao_", "Facção");
        refs("distritos", "distrito", LoreRef::Distrito, "distrito_", "Distrito");

        if (root.contains("dragoes")) {
            const Json& d = root["dragoes"];
            LoreEntry e;
            e.id = "dragoes";
            e.nome = d.at("nome").get<std::string>();
            e.lado = lado(d);
            e.subtitulo = "Mistério";
            e.texto = d.at("resumo").get<std::string>();
            if (d.contains("rumores")) e.detalhes.emplace_back("Rumores", d["rumores"].get<std::string>());
            out.push_back(std::move(e));
        }

        cidade_ = std::move(cidade);
        mundos_ = std::move(mundos);
        eventos_ = std::move(eventos);
        entradas_ = std::move(out);
    } catch (const std::exception& e) {
        if (err) *err = std::string("lore.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const LoreEntry* LoreDatabase::find(const std::string& id) const {
    for (const LoreEntry& e : entradas_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

} // namespace warlock
