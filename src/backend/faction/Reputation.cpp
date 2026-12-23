#include "faction/Reputation.hpp"

#include <algorithm>

#include "quest/Quest.hpp"

namespace warlock {

bool ReputationDefs::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool ReputationDefs::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<ReputationTier> faixas;
        for (const Json& f : root.at("faixas")) {
            faixas.push_back({f.at("min").get<int>(), f.at("nome").get<std::string>(), f.value("descricao", "")});
        }
        if (faixas.empty() || faixas.front().min != Reputation::kMin) {
            throw std::runtime_error("a primeira faixa precisa começar em -100");
        }
        for (size_t i = 1; i < faixas.size(); ++i) {
            if (faixas[i].min <= faixas[i - 1].min) throw std::runtime_error("faixas fora de ordem");
        }
        if (faixas.back().min > Reputation::kMax) throw std::runtime_error("faixa acima de 100");
        const Json ini = root.value("inicial", Json::object());
        inicial_ = ini.value("padrao", 0);
        inicialPropria_ = ini.value("propria_faccao", 0);
        faixas_ = std::move(faixas);
    } catch (const std::exception& e) {
        if (err) *err = std::string("reputacao.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const ReputationTier* ReputationDefs::tier(int valor) const {
    const ReputationTier* out = nullptr;
    for (const ReputationTier& f : faixas_) {
        if (valor >= f.min) out = &f;
    }
    return out;
}

void Reputation::reset(const std::string& faccaoJogador) {
    propria_ = faccaoJogador;
    valores_.clear();
    conversas_.clear();
    mudancas_.clear();
}

int Reputation::value(const std::string& faccao) const {
    const auto it = valores_.find(faccao);
    if (it != valores_.end()) return it->second;
    if (!defs_) return 0;
    return defs_->inicial() + (faccao == propria_ && !faccao.empty() ? defs_->inicialPropria() : 0);
}

void Reputation::adjust(const std::string& faccao, int delta) {
    if (faccao.empty()) return;
    const int antes = value(faccao);
    const int depois = std::clamp(antes + delta, kMin, kMax);
    if (depois == antes) return;
    valores_[faccao] = depois;
    for (Change& c : mudancas_) {
        if (c.faccao == faccao) {
            c.delta += depois - antes;
            return;
        }
    }
    mudancas_.push_back({faccao, depois - antes});
}

bool Reputation::adjustOnce(const std::string& origem, const std::string& faccao, int delta) {
    if (!origem.empty() && !conversas_.insert(origem).second) return false;
    adjust(faccao, delta);
    return true;
}

std::vector<Reputation::Change> Reputation::takeChanges() {
    std::vector<Change> out;
    out.swap(mudancas_);
    out.erase(std::remove_if(out.begin(), out.end(), [](const Change& c) { return c.delta == 0; }), out.end());
    return out;
}

Json Reputation::toJson() const {
    Json valores = Json::object();
    for (const auto& [f, v] : valores_) valores[f] = v;
    return {{"valores", valores}, {"conversas", Json(std::vector<std::string>(conversas_.begin(), conversas_.end()))}};
}

void Reputation::fromJson(const Json& j, const std::string& faccaoJogador, const QuestDatabase& missoes,
                          const QuestLog& diario) {
    reset(faccaoJogador);
    if (!j.is_object() || !j.contains("valores") || !j["valores"].is_object()) {
        for (const QuestDef& q : missoes.all()) {
            if (!diario.completed(q.id)) continue;
            for (const QuestRelationReward& r : q.recompensa.relacoes) adjust(r.faccao, r.valor);
        }
        mudancas_.clear();  // não é novidade para o jogador
        return;
    }
    for (const auto& [f, v] : j["valores"].items()) {
        if (v.is_number_integer()) valores_[f] = std::clamp(v.get<int>(), kMin, kMax);
    }
    if (j.contains("conversas") && j["conversas"].is_array()) {
        for (const Json& c : j["conversas"]) {
            if (c.is_string()) conversas_.insert(c.get<std::string>());
        }
    }
}

} // namespace warlock
