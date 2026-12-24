#include "campaign/Campaign.hpp"

#include <algorithm>
#include <stdexcept>

namespace warlock {

namespace {

std::vector<std::string> stringList(const Json& o, const char* chave) {
    std::vector<std::string> out;
    if (!o.contains(chave)) return out;
    const Json& j = o[chave];
    if (j.is_string()) {
        out.push_back(j.get<std::string>());
    } else if (j.is_array()) {
        for (const Json& v : j) out.push_back(v.get<std::string>());
    } else {
        throw std::runtime_error(std::string("'") + chave + "' deve ser texto ou lista de textos");
    }
    return out;
}

// Leitura tolerante para o save: ignora o que não for texto.
std::vector<std::string> savedStrings(const Json& o, const char* chave) {
    std::vector<std::string> out;
    if (!o.contains(chave) || !o[chave].is_array()) return out;
    for (const Json& v : o[chave]) {
        if (v.is_string()) out.push_back(v.get<std::string>());
    }
    return out;
}

ActDef parseAct(const Json& j) {
    ActDef a;
    a.id = j.at("id").get<std::string>();
    a.rotulo = j.at("rotulo").get<std::string>();
    a.titulo = j.at("titulo").get<std::string>();
    a.resumo = j.at("resumo").get<std::string>();
    a.faixa = j.at("faixa").get<std::string>();
    if (a.id.empty()) throw std::runtime_error("id vazio");
    a.missoes = stringList(j, "missoes");
    if (j.contains("avanco")) a.flags = stringList(j["avanco"], "flag");
    a.aoEntrar = stringList(j, "ao_entrar");
    a.proximo = j.at("proximo").get<std::string>();
    a.missaoInicial = j.value("missao_inicial", "");
    a.pendente = j.value("pendente", false);
    a.avisoPendente = j.value("aviso_pendente", "");
    a.avisoConclusao = j.value("aviso_conclusao", "");
    if (!a.pendente && a.missoes.empty() && a.flags.empty()) {
        throw std::runtime_error("sem missões nem flag de avanço (use \"pendente\": true se o conteúdo ainda não existe)");
    }
    return a;
}

PrologueDef parsePrologue(const Json& j) {
    PrologueDef p;
    p.flag = j.at("flag").get<std::string>();
    p.titulo = j.at("titulo").get<std::string>();
    if (p.flag.empty()) throw std::runtime_error("flag vazia");
    const Json& dicas = j.at("dicas");
    p.dicaContinuar = dicas.at("continuar").get<std::string>();
    p.dicaComecar = dicas.at("comecar").get<std::string>();
    p.dicaPular = dicas.at("pular").get<std::string>();
    p.abertura = stringList(j, "abertura");
    p.fecho = stringList(j, "fecho");
    for (const auto& [raca, paginas] : j.at("racas").items()) {
        (void)paginas;
        p.racas[raca] = stringList(j["racas"], raca.c_str());
    }
    return p;
}

} // namespace

std::vector<std::string> PrologueDef::pages(const std::string& raca, const std::string& jogador) const {
    std::vector<std::string> out = abertura;
    if (const auto it = racas.find(raca); it != racas.end()) out.insert(out.end(), it->second.begin(), it->second.end());
    out.insert(out.end(), fecho.begin(), fecho.end());
    static const std::string kMarca = "{jogador}";
    for (std::string& t : out) {
        for (size_t i = t.find(kMarca); i != std::string::npos; i = t.find(kMarca, i + jogador.size())) {
            t.replace(i, kMarca.size(), jogador);
        }
    }
    return out;
}

// --- CampaignDatabase --------------------------------------------------------

bool CampaignDatabase::loadFromFile(const std::string& path, std::vector<std::string>* errors) {
    Json root;
    std::string err;
    if (!loadJsonFile(path, root, &err)) {
        atos_.clear();
        inicial_.clear();
        prologo_ = {};
        if (errors) errors->push_back(err);
        return false;
    }
    return loadFromJson(root, errors);
}

bool CampaignDatabase::loadFromJson(const Json& root, std::vector<std::string>* errors) {
    atos_.clear();
    inicial_.clear();
    prologo_ = {};
    bool ok = true;
    auto erro = [&](const std::string& msg) {
        ok = false;
        if (errors) errors->push_back("campanha.json: " + msg);
    };
    try {
        inicial_ = root.at("inicial").get<std::string>();
        for (const Json& j : root.at("atos")) {
            const std::string id = j.is_object() && j.contains("id") && j["id"].is_string() ? j["id"].get<std::string>() : "?";
            try {
                ActDef a = parseAct(j);
                if (find(a.id)) erro("ato duplicado: " + a.id);
                else atos_.push_back(std::move(a));
            } catch (const std::exception& e) {
                erro("ato inválido (" + id + "): " + e.what());
            }
        }
    } catch (const std::exception& e) {
        erro(e.what());
    }
    try {
        if (root.is_object() && root.contains("prologo")) prologo_ = parsePrologue(root["prologo"]);
    } catch (const std::exception& e) {
        erro(std::string("prólogo inválido: ") + e.what());
    }
    // Segue a corrente de atos só quando todos foram lidos: evita erros em cascata.
    if (ok) {
        if (!find(inicial_)) erro("ato inicial inexistente: " + inicial_);
        for (const ActDef& a : atos_) {
            if (!a.proximo.empty() && !find(a.proximo)) erro("'" + a.id + "' aponta para ato seguinte inexistente: " + a.proximo);
        }
    }
    if (ok) {
        std::set<std::string> vistos;
        const ActDef* a = find(inicial_);
        while (a && vistos.insert(a->id).second) a = find(a->proximo);
        if (a) erro("os atos formam um ciclo em '" + a->id + "'");
        for (const ActDef& solto : atos_) {
            if (!vistos.count(solto.id)) erro("ato nunca alcançado: " + solto.id);
        }
    }
    if (!ok) {
        atos_.clear();
        inicial_.clear();
        prologo_ = {};
    }
    return ok;
}

bool CampaignDatabase::validateQuests(const QuestDatabase& missoes, std::vector<std::string>* errors) const {
    bool ok = true;
    for (const ActDef& a : atos_) {
        for (const std::string& m : a.missoes) {
            if (missoes.find(m)) continue;
            ok = false;
            if (errors) errors->push_back("campanha.json: '" + a.id + "' exige missão inexistente: " + m);
        }
        if (!a.missaoInicial.empty() && !missoes.find(a.missaoInicial)) {
            ok = false;
            if (errors) errors->push_back("campanha.json: '" + a.id + "' começa com missão inexistente: " + a.missaoInicial);
        }
    }
    return ok;
}

bool CampaignDatabase::validateFlags(const std::set<std::string>& conhecidas, std::vector<std::string>* errors) const {
    std::set<std::string> todas = conhecidas;
    for (const ActDef& a : atos_) todas.insert(a.aoEntrar.begin(), a.aoEntrar.end());
    bool ok = true;
    for (const ActDef& a : atos_) {
        for (const std::string& f : a.flags) {
            if (todas.count(f)) continue;
            ok = false;
            if (errors) errors->push_back("campanha.json: '" + a.id + "' espera flag que ninguém define: " + f);
        }
    }
    return ok;
}

bool CampaignDatabase::validatePrologue(const std::vector<std::string>& racas, std::vector<std::string>* errors) const {
    if (prologo_.empty()) return true;  // sem prólogo: o jogo começa direto
    bool ok = true;
    for (const std::string& r : racas) {
        const auto it = prologo_.racas.find(r);
        if (it != prologo_.racas.end() && !it->second.empty()) continue;
        ok = false;
        if (errors) errors->push_back("campanha.json: prólogo sem texto para a raça " + r);
    }
    return ok;
}

const ActDef* CampaignDatabase::find(const std::string& id) const {
    for (const ActDef& a : atos_) {
        if (a.id == id) return &a;
    }
    return nullptr;
}

const ActDef* CampaignDatabase::finalAct() const {
    for (const ActDef& a : atos_) {
        if (a.proximo.empty()) return &a;
    }
    return nullptr;
}

// --- Campaign ----------------------------------------------------------------

void Campaign::bind(const CampaignDatabase* db, const QuestLog* missoes, std::set<std::string>* flags) {
    db_ = db;
    missoes_ = missoes;
    flags_ = flags;
}

void Campaign::clear() {
    ato_.clear();
    concluidos_.clear();
    concluida_ = false;
    finais_.clear();
    eventos_.clear();
}

void Campaign::applyEntryFlags(const ActDef& ato) {
    if (flags_) flags_->insert(ato.aoEntrar.begin(), ato.aoEntrar.end());
}

void Campaign::enter(const ActDef& ato) {
    ato_ = ato.id;
    applyEntryFlags(ato);
    eventos_.push_back({CampaignEvent::Tipo::NovoAto, ato.id});
}

void Campaign::begin() {
    clear();
    if (const ActDef* a = db_ ? db_->find(db_->inicial()) : nullptr) enter(*a);
}

const ActDef* Campaign::current() const {
    return db_ && !concluida_ ? db_->find(ato_) : nullptr;
}

bool Campaign::actCompleted(const std::string& id) const {
    return std::find(concluidos_.begin(), concluidos_.end(), id) != concluidos_.end();
}

std::set<std::string> endingsInSave(const Json& extra) {
    if (!extra.is_object() || !extra.contains("campanha") || !extra["campanha"].is_object()) return {};
    const auto v = savedStrings(extra["campanha"], "finais");
    return {v.begin(), v.end()};
}

bool Campaign::prologuePending() const {
    return db_ && !db_->prologo().empty() && current() && ato_ == db_->inicial() && flags_ &&
           !flags_->count(db_->prologo().flag);
}

std::string Campaign::questToStart() const {
    const ActDef* a = current();
    return a && missoes_ && missoes_->available(a->missaoInicial) ? a->missaoInicial : std::string();
}

bool Campaign::conditionMet(const ActDef& ato) const {
    const bool missoes = std::all_of(ato.missoes.begin(), ato.missoes.end(),
                                     [&](const std::string& m) { return missoes_ && missoes_->completed(m); });
    const bool flags = std::all_of(ato.flags.begin(), ato.flags.end(),
                                   [&](const std::string& f) { return flags_ && flags_->count(f) > 0; });
    return missoes && flags;
}

bool Campaign::update() {
    const ActDef* a = current();
    if (!a || a->pendente || !conditionMet(*a)) return false;
    concluidos_.push_back(a->id);
    if (const ActDef* prox = db_->find(a->proximo)) {
        enter(*prox);
    } else {
        concluida_ = true;
        eventos_.push_back({CampaignEvent::Tipo::CampanhaConcluida, a->id});
    }
    return true;
}

bool Campaign::jumpTo(const std::string& id) {
    if (!db_ || !db_->find(id)) return false;
    concluidos_.clear();
    concluida_ = false;
    eventos_.clear();
    const ActDef* a = db_->find(db_->inicial());
    while (a && a->id != id) {
        applyEntryFlags(*a);
        concluidos_.push_back(a->id);
        a = db_->find(a->proximo);
    }
    if (!a) return false;
    enter(*a);
    return true;
}

void Campaign::unlockEnding(const std::string& id) {
    if (!id.empty()) finais_.insert(id);
}

std::vector<CampaignEvent> Campaign::takeEvents() {
    std::vector<CampaignEvent> out;
    out.swap(eventos_);
    return out;
}

Json Campaign::toJson() const {
    return Json{{"ato", ato_},
                {"concluidos", concluidos_},
                {"concluida", concluida_},
                {"finais", std::vector<std::string>(finais_.begin(), finais_.end())}};
}

void Campaign::fromJson(const Json& j) {
    clear();
    if (!db_) return;
    if (j.is_object()) {
        for (const std::string& f : savedStrings(j, "finais")) finais_.insert(f);
        for (const std::string& a : savedStrings(j, "concluidos")) {
            if (db_->find(a) && !actCompleted(a)) concluidos_.push_back(a);
        }
        concluida_ = j.contains("concluida") && j["concluida"].is_boolean() && j["concluida"].get<bool>();
        if (j.contains("ato") && j["ato"].is_string()) ato_ = j["ato"].get<std::string>();
    }
    // Garante as flags de entrada: um ato pode ganhar flags novas depois do save.
    for (const std::string& a : concluidos_) applyEntryFlags(*db_->find(a));
    if (concluida_) return;
    if (const ActDef* a = db_->find(ato_)) {
        applyEntryFlags(*a);
        return;
    }
    const ActDef* a = db_->find(db_->inicial());
    while (a && actCompleted(a->id)) a = db_->find(a->proximo);
    if (a) enter(*a);
    else concluida_ = !db_->empty();  // todos os atos que restaram já foram concluídos
}

} // namespace warlock
