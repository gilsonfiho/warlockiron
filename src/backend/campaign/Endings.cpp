#include "campaign/Endings.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace warlock {

namespace {

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

// Remove endereços (soltos ou entre parênteses), que não cabem na tela de créditos.
std::string semUrls(std::string s) {
    for (size_t i = s.find("http"); i != std::string::npos; i = s.find("http")) {
        size_t f = s.find_first_of(" )", i);
        if (f == std::string::npos) f = s.size();
        if (i > 0 && s[i - 1] == '(' && f < s.size() && s[f] == ')') {
            size_t a = i - 1;
            if (a > 0 && s[a - 1] == ' ') --a;
            s.erase(a, f - a + 1);
        } else {
            s.erase(i, f - i);
        }
    }
    return s;
}

std::string substituir(std::string texto, const std::string& jogador) {
    const std::string marca = "{jogador}";
    for (size_t i = texto.find(marca); i != std::string::npos; i = texto.find(marca, i + jogador.size())) {
        texto.replace(i, marca.size(), jogador);
    }
    return texto;
}

std::vector<std::string> lista(const Json& o, const char* chave) {
    return o.value(chave, std::vector<std::string>{});
}

EndingDef parseEnding(const Json& j) {
    EndingDef e;
    e.id = j.at("id").get<std::string>();
    e.titulo = j.at("titulo").get<std::string>();
    e.imagem = j.value("imagem", "");
    e.paginas = lista(j, "paginas");
    if (e.id.empty() || e.paginas.empty()) throw std::runtime_error("final sem id ou sem páginas");
    for (const Json& c : j.at("condicoes")) {
        EndingCondition cond;
        cond.flags = lista(c, "flags");
        for (const Json& r : c.value("reputacao", Json::array())) {
            DialogueCondition d;
            d.tipo = DialogueCondition::Tipo::Reputacao;
            d.faccao = r.at("faccao").get<std::string>();
            d.min = r.value("min", d.min);
            d.max = r.value("max", d.max);
            cond.reputacao.push_back(d);
        }
        e.condicoes.push_back(std::move(cond));
    }
    for (const Json& v : j.value("variantes", Json::array())) {
        e.variantes.push_back({v.at("flag").get<std::string>(), lista(v, "paginas")});
    }
    return e;
}

} // namespace

std::vector<std::string> EndingDef::pages(const std::set<std::string>& flags, const std::string& jogador) const {
    std::vector<std::string> out;
    for (const auto& p : paginas) out.push_back(substituir(p, jogador));
    for (const auto& v : variantes) {
        if (!flags.count(v.flag)) continue;
        for (const auto& p : v.paginas) out.push_back(substituir(p, jogador));
    }
    return out;
}

std::vector<std::string> assetCredits(const std::string& markdown) {
    std::vector<std::string> out;
    std::set<std::string> vistos;
    int licenca = -1;  // coluna da licença na tabela atual (-1 = fora de tabela)
    std::istringstream in(markdown);
    std::string linha;
    while (std::getline(in, linha)) {
        linha = trim(linha);
        if (linha.rfind("Attribution (", 0) == 0) {
            out.push_back(semUrls(linha));
            continue;
        }
        if (linha.empty() || linha.front() != '|') {
            licenca = -1;
            continue;
        }
        std::vector<std::string> cel;
        std::istringstream cols(linha.substr(1));
        for (std::string c; std::getline(cols, c, '|');) cel.push_back(trim(c));
        const auto it = std::find(cel.begin(), cel.end(), "License");
        if (it != cel.end()) {
            licenca = static_cast<int>(it - cel.begin());
            continue;
        }
        if (licenca < 0 || static_cast<int>(cel.size()) <= licenca || cel[0].find("---") == 0) continue;
        const std::string lic = semUrls(cel[static_cast<size_t>(licenca)]);
        const std::string autor = cel[1] == "—" ? std::string() : ", de " + cel[1];
        const std::string item = cel[0] + autor + " (" + lic + ")";
        if (vistos.insert(item).second) out.push_back(item);
    }
    return out;
}

bool EndingDatabase::loadFromFile(const std::string& path, std::vector<std::string>* errors) {
    std::string err;
    Json root;
    if (!loadJsonFile(path, root, &err)) {
        if (errors) errors->push_back(err);
        return false;
    }
    return loadFromJson(root, errors);
}

bool EndingDatabase::loadFromJson(const Json& root, std::vector<std::string>* errors) {
    *this = EndingDatabase{};
    try {
        flagDecisao_ = root.at("flag_decisao").get<std::string>();
        flagVisto_ = root.at("flag_visto").get<std::string>();
        const Json& t = root.at("textos");
        auto texto = [&](const char* k) { return t.at(k).get<std::string>(); };
        textos_ = {texto("rotulo"), texto("continuar"), texto("creditos"), texto("pular"),
                   texto("acelerar"), texto("fim"), texto("vistos"), texto("nao_visto"),
                   texto("explorar"), texto("explorar_dica"), texto("menu"), texto("menu_dica"), texto("diario")};
        std::set<std::string> ids;
        for (const Json& j : root.at("finais")) {
            finais_.push_back(parseEnding(j));
            if (!ids.insert(finais_.back().id).second) throw std::runtime_error("id repetido: " + finais_.back().id);
        }
        if (finais_.size() < 2) throw std::runtime_error("são precisos pelo menos 2 finais");
        for (const Json& c : root.at("creditos")) {
            creditos_.push_back({c.at("titulo").get<std::string>(), lista(c, "linhas")});
        }
        if (root.contains("creditos_assets")) {
            arquivoCreditos_ = root["creditos_assets"].at("arquivo").get<std::string>();
            tituloCreditos_ = root["creditos_assets"].at("titulo").get<std::string>();
        }
    } catch (const std::exception& e) {
        *this = EndingDatabase{};
        if (errors) errors->push_back(std::string("finais.json: ") + e.what());
        return false;
    }
    return true;
}

bool EndingDatabase::loadAssetCredits(const std::string& assetsDir, std::vector<std::string>* errors) {
    if (arquivoCreditos_.empty()) return true;
    std::ifstream f(assetsDir + "/" + arquivoCreditos_, std::ios::binary);
    std::stringstream texto;
    texto << f.rdbuf();
    CreditsSection s{tituloCreditos_, assetCredits(texto.str())};
    if (s.linhas.empty()) {
        if (errors) errors->push_back("finais.json: sem créditos em " + arquivoCreditos_);
        return false;
    }
    creditos_.push_back(std::move(s));
    return true;
}

const EndingDef* EndingDatabase::choose(const std::set<std::string>& flags, const Reputation& reputacao) const {
    std::set<std::string> copia = flags;
    DialogueContext ctx;
    ctx.flags = &copia;
    ctx.reputacao = const_cast<Reputation*>(&reputacao);  // só leitura
    for (const EndingDef& e : finais_) {
        for (const EndingCondition& c : e.condicoes) {
            const bool temFlags = std::all_of(c.flags.begin(), c.flags.end(),
                                              [&](const std::string& f) { return flags.count(f) > 0; });
            if (temFlags && checkConditions(c.reputacao, ctx)) return &e;
        }
    }
    return nullptr;
}

const EndingDef* EndingDatabase::find(const std::string& id) const {
    for (const EndingDef& e : finais_) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

} // namespace warlock
