#include "dialogue/Dialogue.hpp"

#include <algorithm>
#include <filesystem>
#include <limits>
#include <stdexcept>

namespace warlock {
namespace fs = std::filesystem;

namespace {

constexpr size_t kOpcaoEncerrar = std::numeric_limits<size_t>::max();

std::vector<std::string> stringList(const Json& j) {
    std::vector<std::string> out;
    if (j.is_string()) {
        out.push_back(j.get<std::string>());
    } else if (j.is_array()) {
        for (const Json& v : j) out.push_back(v.get<std::string>());
    } else {
        throw std::runtime_error("esperado texto ou lista de textos");
    }
    return out;
}

std::vector<DialogueCondition> parseConditions(const Json& arr) {
    std::vector<DialogueCondition> out;
    if (arr.is_object()) {  // atalho: um objeto com várias chaves
        Json lista = Json::array();
        for (const auto& [k, v] : arr.items()) {
            Json o = Json::object();
            o[k] = v;
            lista.push_back(std::move(o));
        }
        return parseConditions(lista);
    }
    for (const Json& c : arr) {
        if (!c.is_object() || c.size() != 1) {
            throw std::runtime_error("cada condição deve ser um objeto com uma chave");
        }
        const auto it = c.begin();
        DialogueCondition dc;
        const std::string& k = it.key();
        if (k == "raca_jogador") dc.tipo = DialogueCondition::Tipo::RacaJogador;
        else if (k == "raca_jogador_nao") dc.tipo = DialogueCondition::Tipo::RacaJogadorNao;
        else if (k == "faccao_jogador") dc.tipo = DialogueCondition::Tipo::FaccaoJogador;
        else if (k == "atitude") dc.tipo = DialogueCondition::Tipo::Atitude;
        else if (k == "atitude_faccao") dc.tipo = DialogueCondition::Tipo::AtitudeFaccao;
        else if (k == "flag") dc.tipo = DialogueCondition::Tipo::Flag;
        else if (k == "sem_flag") dc.tipo = DialogueCondition::Tipo::SemFlag;
        else if (k == "missao_disponivel") dc.tipo = DialogueCondition::Tipo::MissaoDisponivel;
        else if (k == "missao_ativa") dc.tipo = DialogueCondition::Tipo::MissaoAtiva;
        else if (k == "missao_pronta") dc.tipo = DialogueCondition::Tipo::MissaoPronta;
        else if (k == "missao_concluida") dc.tipo = DialogueCondition::Tipo::MissaoConcluida;
        else if (k == "missao_falha") dc.tipo = DialogueCondition::Tipo::MissaoFalha;
        else if (k == "reputacao") {
            const Json& r = it.value();
            dc.tipo = DialogueCondition::Tipo::Reputacao;
            dc.faccao = r.at("faccao").get<std::string>();
            if (!r.contains("min") && !r.contains("max")) throw std::runtime_error("reputacao precisa de min ou max");
            dc.min = r.value("min", dc.min);
            dc.max = r.value("max", dc.max);
            out.push_back(std::move(dc));
            continue;
        }
        else throw std::runtime_error("condição desconhecida: " + k);
        const bool deFaccao = dc.tipo == DialogueCondition::Tipo::AtitudeFaccao;
        if (deFaccao) dc.faccao = it.value().at("faccao").get<std::string>();
        dc.valores = stringList(deFaccao ? it.value().at("atitude") : it.value());
        if (deFaccao || dc.tipo == DialogueCondition::Tipo::Atitude) {
            for (const auto& v : dc.valores) {
                Attitude a;
                if (!parseAttitude(v, a)) throw std::runtime_error("atitude desconhecida: " + v);
            }
        }
        out.push_back(std::move(dc));
    }
    return out;
}

std::vector<DialogueAction> parseActions(const Json& arr) {
    std::vector<DialogueAction> out;
    for (const Json& a : arr) {
        if (!a.is_object() || a.size() != 1) {
            throw std::runtime_error("cada ação deve ser um objeto com uma chave");
        }
        const auto it = a.begin();
        const std::string& k = it.key();
        DialogueAction da;
        if (k == "ajustar_relacao") {
            da.tipo = DialogueAction::Tipo::AjustarRelacao;
            if (it.value().is_number()) {
                da.valor = it.value().get<int>();
            } else {
                da.alvo = it.value().value("faccao", "");
                da.valor = it.value().at("valor").get<int>();
            }
        } else if (k == "definir_flag") {
            da.tipo = DialogueAction::Tipo::DefinirFlag;
            da.alvo = it.value().get<std::string>();
        } else if (k == "remover_flag") {
            da.tipo = DialogueAction::Tipo::RemoverFlag;
            da.alvo = it.value().get<std::string>();
        } else if (k == "iniciar_missao") {
            da.tipo = DialogueAction::Tipo::IniciarMissao;
            da.alvo = it.value().get<std::string>();
        } else if (k == "concluir_missao") {
            da.tipo = DialogueAction::Tipo::ConcluirMissao;
            da.alvo = it.value().get<std::string>();
        } else if (k == "falhar_missao") {
            da.tipo = DialogueAction::Tipo::FalharMissao;
            da.alvo = it.value().get<std::string>();
        } else {
            throw std::runtime_error("ação desconhecida: " + k);
        }
        out.push_back(std::move(da));
    }
    return out;
}

std::string proximoDe(const Json& o) {
    if (!o.contains("proximo") || o["proximo"].is_null()) return "";
    const std::string p = o["proximo"].get<std::string>();
    return p == "fim" ? std::string() : p;
}

DialogueDef parseDialogue(const Json& j) {
    DialogueDef d;
    d.id = j.at("id").get<std::string>();
    d.inicio = j.value("inicio", "inicio");
    if (j.contains("entradas")) {
        for (const Json& e : j["entradas"]) {
            DialogueEntry de;
            de.no = e.at("no").get<std::string>();
            if (e.contains("condicoes")) de.condicoes = parseConditions(e["condicoes"]);
            d.entradas.push_back(std::move(de));
        }
    }
    for (const auto& [nodeId, n] : j.at("nos").items()) {
        DialogueNode node;
        node.id = nodeId;
        node.falante = n.value("falante", "");
        node.texto = n.at("texto").get<std::string>();
        if (n.contains("acoes")) node.acoes = parseActions(n["acoes"]);
        if (n.contains("opcoes")) {
            for (const Json& o : n["opcoes"]) {
                DialogueOption opt;
                opt.texto = o.at("texto").get<std::string>();
                opt.proximo = proximoDe(o);
                if (o.contains("condicoes")) opt.condicoes = parseConditions(o["condicoes"]);
                if (o.contains("acoes")) opt.acoes = parseActions(o["acoes"]);
                node.opcoes.push_back(std::move(opt));
            }
        }
        d.nos.emplace(nodeId, std::move(node));
    }
    return d;
}

// Confere se todo nó citado existe.
bool validate(const DialogueDef& d, std::string& err) {
    if (!d.node(d.inicio)) {
        err = "nó inicial '" + d.inicio + "' não existe";
        return false;
    }
    for (const auto& e : d.entradas) {
        if (!d.node(e.no)) {
            err = "entrada aponta para nó inexistente '" + e.no + "'";
            return false;
        }
    }
    for (const auto& [id, n] : d.nos) {
        for (const auto& o : n.opcoes) {
            if (!o.proximo.empty() && !d.node(o.proximo)) {
                err = "nó '" + id + "' tem opção para nó inexistente '" + o.proximo + "'";
                return false;
            }
        }
    }
    return true;
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

} // namespace

const DialogueNode* DialogueDef::node(const std::string& nodeId) const {
    const auto it = nos.find(nodeId);
    return it == nos.end() ? nullptr : &it->second;
}

Attitude DialogueContext::atitude() const { return atitude(faccaoNpc); }

Attitude DialogueContext::atitude(const std::string& faccao) const {
    if (!faccoes || faccao.empty() || faccaoJogador.empty()) return Attitude::Neutro;
    return faccoes->attitude(faccao, faccaoJogador);
}

bool parseAttitude(const std::string& s, Attitude& out) {
    if (s == "hostil") { out = Attitude::Hostil; return true; }
    if (s == "neutro") { out = Attitude::Neutro; return true; }
    if (s == "amigavel" || s == "amigável") { out = Attitude::Amigavel; return true; }
    return false;
}

bool checkCondition(const DialogueCondition& c, const DialogueContext& ctx) {
    using T = DialogueCondition::Tipo;
    switch (c.tipo) {
    case T::RacaJogador: return contains(c.valores, ctx.racaJogador);
    case T::RacaJogadorNao: return !contains(c.valores, ctx.racaJogador);
    case T::FaccaoJogador: return contains(c.valores, ctx.faccaoJogador);
    case T::Atitude:
    case T::AtitudeFaccao: {
        const Attitude atual = c.tipo == T::Atitude ? ctx.atitude() : ctx.atitude(c.faccao);
        for (const auto& v : c.valores) {
            Attitude a;
            if (parseAttitude(v, a) && a == atual) return true;
        }
        return false;
    }
    case T::Flag:
        if (!ctx.flags) return false;
        for (const auto& v : c.valores) {
            if (!ctx.flags->count(v)) return false;
        }
        return true;
    case T::SemFlag:
        if (!ctx.flags) return true;
        for (const auto& v : c.valores) {
            if (ctx.flags->count(v)) return false;
        }
        return true;
    case T::MissaoDisponivel:
    case T::MissaoAtiva:
    case T::MissaoPronta:
    case T::MissaoConcluida:
    case T::MissaoFalha:
        if (!ctx.missoes) return false;
        for (const auto& v : c.valores) {
            const bool ok = c.tipo == T::MissaoDisponivel ? ctx.missoes->available(v)
                            : c.tipo == T::MissaoAtiva    ? ctx.missoes->active(v)
                            : c.tipo == T::MissaoPronta   ? ctx.missoes->ready(v)
                            : c.tipo == T::MissaoConcluida ? ctx.missoes->completed(v)
                                                           : ctx.missoes->failed(v);
            if (!ok) return false;
        }
        return true;
    case T::Reputacao: {
        const int v = ctx.reputacao ? ctx.reputacao->value(c.faccao) : 0;
        return v >= c.min && v <= c.max;
    }
    }
    return false;
}

bool checkConditions(const std::vector<DialogueCondition>& cs, const DialogueContext& ctx) {
    return std::all_of(cs.begin(), cs.end(),
                       [&](const DialogueCondition& c) { return checkCondition(c, ctx); });
}

void applyAction(const DialogueAction& a, DialogueContext& ctx) {
    using T = DialogueAction::Tipo;
    switch (a.tipo) {
    case T::AjustarRelacao: {
        const std::string alvo = a.alvo.empty() ? ctx.faccaoNpc : a.alvo;
        if (alvo.empty()) break;
        if (ctx.faccoes && !ctx.faccaoJogador.empty()) ctx.faccoes->adjustRelation(alvo, ctx.faccaoJogador, a.valor);
        if (ctx.reputacao) ctx.reputacao->adjustOnce(ctx.origem.empty() ? "" : ctx.origem + ":" + alvo, alvo, a.valor);
        break;
    }
    case T::DefinirFlag:
        if (ctx.flags) ctx.flags->insert(a.alvo);
        break;
    case T::RemoverFlag:
        if (ctx.flags) ctx.flags->erase(a.alvo);
        break;
    case T::IniciarMissao:
        if (ctx.missoes) ctx.missoes->start(a.alvo);
        break;
    case T::ConcluirMissao:
        if (ctx.missoes) ctx.missoes->complete(a.alvo);
        break;
    case T::FalharMissao:
        if (ctx.missoes) ctx.missoes->fail(a.alvo);
        break;
    }
}

// --- DialogueRegistry --------------------------------------------------------

bool DialogueRegistry::loadDirectory(const std::string& dirPath, std::vector<std::string>* errors) {
    std::error_code ec;
    const fs::path dir = pathFromUtf8(dirPath);
    if (!fs::is_directory(dir, ec)) {
        if (errors) errors->push_back("pasta de diálogos não encontrada: " + dirPath);
        return false;
    }
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());  // ordem estável entre plataformas
    bool ok = true;
    for (const auto& f : files) ok = loadFile(pathToUtf8(f), errors) && ok;
    return ok;
}

bool DialogueRegistry::loadFile(const std::string& path, std::vector<std::string>* errors) {
    Json root;
    std::string err;
    if (!loadJsonFile(path, root, &err)) {
        if (errors) errors->push_back(err);
        return false;
    }
    return loadFromJson(root, errors, path);
}

bool DialogueRegistry::loadFromJson(const Json& root, std::vector<std::string>* errors,
                                    const std::string& origem) {
    const std::string prefixo = origem.empty() ? std::string() : origem + ": ";
    std::vector<const Json*> lista;
    if (root.is_object() && root.contains("dialogos")) {
        for (const Json& d : root["dialogos"]) lista.push_back(&d);
    } else {
        lista.push_back(&root);
    }
    bool ok = true;
    for (const Json* j : lista) {
        std::string id = j->is_object() ? j->value("id", std::string("?")) : std::string("?");
        try {
            DialogueDef d = parseDialogue(*j);
            std::string err;
            if (!validate(d, err)) throw std::runtime_error(err);
            if (dialogos_.count(d.id)) throw std::runtime_error("id repetido");
            dialogos_.emplace(d.id, std::move(d));
        } catch (const std::exception& e) {
            ok = false;
            if (errors) errors->push_back(prefixo + "diálogo '" + id + "' inválido: " + e.what());
        }
    }
    return ok;
}

std::set<std::string> DialogueRegistry::definedFlags() const {
    std::set<std::string> out;
    auto coleta = [&](const std::vector<DialogueAction>& acoes) {
        for (const DialogueAction& a : acoes) {
            if (a.tipo == DialogueAction::Tipo::DefinirFlag) out.insert(a.alvo);
        }
    };
    for (const auto& [id, d] : dialogos_) {
        for (const auto& [noId, no] : d.nos) {
            coleta(no.acoes);
            for (const DialogueOption& o : no.opcoes) coleta(o.acoes);
        }
    }
    return out;
}

const DialogueDef* DialogueRegistry::find(const std::string& id) const {
    const auto it = dialogos_.find(id);
    return it == dialogos_.end() ? nullptr : &it->second;
}

// --- DialogueSession ---------------------------------------------------------

bool DialogueSession::start(const DialogueDef& def, const DialogueContext& ctx) {
    def_ = &def;
    ctx_ = ctx;
    std::string inicio = def.inicio;
    for (const auto& e : def.entradas) {
        if (checkConditions(e.condicoes, ctx_)) {
            inicio = e.no;
            break;
        }
    }
    enter(inicio);
    return active();
}

void DialogueSession::end() {
    def_ = nullptr;
    node_ = nullptr;
    visiveis_.clear();
}

void DialogueSession::enter(const std::string& nodeId) {
    node_ = def_ ? def_->node(nodeId) : nullptr;
    if (!node_) {
        end();
        return;
    }
    ctx_.origem = def_->id + ":" + node_->id;
    for (const auto& a : node_->acoes) applyAction(a, ctx_);
    refreshOptions();
}

void DialogueSession::refreshOptions() {
    visiveis_.clear();
    if (!node_) return;
    for (size_t i = 0; i < node_->opcoes.size(); ++i) {
        if (checkConditions(node_->opcoes[i].condicoes, ctx_)) {
            visiveis_.push_back({substitute(node_->opcoes[i].texto), i});
        }
    }
    // Nunca deixa o jogador sem saída.
    if (visiveis_.empty()) visiveis_.push_back({"(Encerrar conversa)", kOpcaoEncerrar});
}

bool DialogueSession::escolher(size_t i) {
    if (!active() || i >= visiveis_.size()) return false;
    const size_t idx = visiveis_[i].indice;
    if (idx == kOpcaoEncerrar) {
        end();
        return true;
    }
    const DialogueOption& opt = node_->opcoes[idx];
    ctx_.origem = def_->id + ":" + node_->id + ":" + std::to_string(idx);
    for (const auto& a : opt.acoes) applyAction(a, ctx_);
    if (opt.proximo.empty()) {
        end();
    } else {
        enter(opt.proximo);
    }
    return true;
}

bool DialogueSession::falaDoJogador() const { return node_ && node_->falante == "jogador"; }

std::string DialogueSession::falante() const {
    if (!node_) return "";
    if (node_->falante.empty()) return ctx_.nomeNpc;
    if (node_->falante == "jogador") return ctx_.nomeJogador;
    return substitute(node_->falante);
}

std::string DialogueSession::texto() const { return node_ ? substitute(node_->texto) : ""; }

std::string DialogueSession::substitute(const std::string& s) const {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 9, "{jogador}") == 0) {
            out += ctx_.nomeJogador;
            i += 9;
        } else if (s.compare(i, 5, "{npc}") == 0) {
            out += ctx_.nomeNpc;
            i += 5;
        } else {
            out += s[i++];
        }
    }
    return out;
}

} // namespace warlock
