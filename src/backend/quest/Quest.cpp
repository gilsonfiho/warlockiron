#include "quest/Quest.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>

namespace warlock {
namespace fs = std::filesystem;

namespace {

std::vector<std::string> stringList(const Json& j) {
    std::vector<std::string> out;
    if (j.is_string()) {
        out.push_back(j.get<std::string>());
    } else if (j.is_array()) {
        for (const Json& v : j) out.push_back(v.get<std::string>());
    } else if (!j.is_null()) {
        throw std::runtime_error("esperado texto ou lista de textos");
    }
    return out;
}

std::vector<std::string> optList(const Json& o, const char* chave) {
    return o.contains(chave) ? stringList(o[chave]) : std::vector<std::string>{};
}

ObjectiveType parseObjectiveType(const std::string& s) {
    if (s == "falar") return ObjectiveType::Falar;
    if (s == "matar") return ObjectiveType::Matar;
    if (s == "coletar") return ObjectiveType::Coletar;
    if (s == "entregar") return ObjectiveType::Entregar;
    if (s == "chegar") return ObjectiveType::Chegar;
    if (s == "abrir") return ObjectiveType::Abrir;
    if (s == "portal") return ObjectiveType::Portal;
    throw std::runtime_error("tipo de objetivo desconhecido: " + s);
}

QuestObjective parseObjective(const Json& j) {
    QuestObjective o;
    o.tipo = parseObjectiveType(j.at("tipo").get<std::string>());
    o.alvo = j.value("alvo", "");
    o.npc = j.value("npc", "");
    o.quantidade = std::max(1, j.value("quantidade", 1));
    o.descricao = j.at("descricao").get<std::string>();
    o.opcional = j.value("opcional", false);
    if (j.contains("posicao")) {
        const Json& p = j["posicao"];
        if (!p.is_array() || p.size() != 2) throw std::runtime_error("posicao deve ser [x, z]");
        o.temPosicao = true;
        o.x = p[0].get<float>();
        o.z = p[1].get<float>();
        o.raio = j.value("raio", 6.0f);
    }
    if (j.contains("cena")) {
        const Json& c = j["cena"];
        o.cena = {c.value("rotulo", ""), c.at("titulo").get<std::string>(), c.at("texto").get<std::string>()};
    }
    switch (o.tipo) {
    case ObjectiveType::Abrir:
        if (o.alvo != "inventario" && o.alvo != "glossario" && o.alvo != "diario") {
            throw std::runtime_error("abrir precisa de alvo inventario, glossario ou diario");
        }
        o.quantidade = 1;
        break;
    case ObjectiveType::Portal:
        o.raio = j.value("raio", 8.0f);
        o.quantidade = 1;
        break;
    case ObjectiveType::Chegar:
        if (o.alvo.empty() && !o.temPosicao) throw std::runtime_error("chegar precisa de alvo (distrito) ou posicao");
        o.quantidade = 1;
        break;
    case ObjectiveType::Falar:
        if (o.alvo.empty()) throw std::runtime_error("falar precisa de alvo (npc)");
        o.quantidade = 1;
        break;
    case ObjectiveType::Entregar:
        if (o.alvo.empty() || o.npc.empty()) throw std::runtime_error("entregar precisa de alvo (item) e npc");
        break;
    case ObjectiveType::Matar:
    case ObjectiveType::Coletar:
        if (o.alvo.empty()) throw std::runtime_error("objetivo sem alvo");
        break;
    }
    return o;
}

QuestDef parseQuest(const Json& j) {
    QuestDef d;
    d.id = j.at("id").get<std::string>();
    d.titulo = j.at("titulo").get<std::string>();
    d.descricao = j.value("descricao", "");
    d.distrito = j.value("distrito", "");
    const std::string tipo = j.value("tipo", "secundaria");
    if (tipo == "principal") d.tipo = MissionKind::Principal;
    else if (tipo == "secundaria") d.tipo = MissionKind::Secundaria;
    else throw std::runtime_error("tipo de missão desconhecido: " + tipo);
    d.sequencial = j.value("ordem", "sequencial") != "livre";
    d.entrega = j.value("entrega", "");
    d.textoConclusao = j.value("texto_conclusao", "");
    if (j.contains("requisitos")) {
        const Json& r = j["requisitos"];
        d.requisitos.nivelMin = r.value("nivel_min", 0);
        d.requisitos.flags = optList(r, "flag");
        d.requisitos.semFlags = optList(r, "sem_flag");
        d.requisitos.concluidas = optList(r, "missao_concluida");
        if (r.contains("reputacao")) {
            for (const Json& i : r["reputacao"]) {
                d.requisitos.reputacao.push_back({i.at("faccao").get<std::string>(), i.at("min").get<int>()});
            }
        }
    }
    for (const Json& o : j.at("objetivos")) d.objetivos.push_back(parseObjective(o));
    if (d.objetivos.empty()) throw std::runtime_error("missão sem objetivos");
    if (j.contains("recompensa")) {
        const Json& r = j["recompensa"];
        d.recompensa.xp = r.value("xp", static_cast<int64_t>(-1));
        if (r.contains("itens")) {
            for (const Json& i : r["itens"]) {
                d.recompensa.itens.push_back({i.at("item").get<std::string>(), std::max(1, i.value("quantidade", 1))});
            }
        }
        d.recompensa.flags = optList(r, "flags");
        if (r.contains("relacoes")) {
            for (const Json& i : r["relacoes"]) {
                d.recompensa.relacoes.push_back({i.at("faccao").get<std::string>(), i.at("valor").get<int>()});
            }
        }
    }
    d.aoIniciar = optList(j, "ao_iniciar");
    d.falhaSeFlag = optList(j, "falha_se_flag");
    d.aoFalhar = optList(j, "ao_falhar");
    return d;
}

} // namespace

const char* questStatusName(QuestStatus s) {
    switch (s) {
    case QuestStatus::NaoIniciada: return "nao_iniciada";
    case QuestStatus::Ativa: return "ativa";
    case QuestStatus::Concluida: return "concluida";
    case QuestStatus::Falha: return "falha";
    }
    return "nao_iniciada";
}

const char* objectiveTypeName(ObjectiveType t) {
    switch (t) {
    case ObjectiveType::Falar: return "falar";
    case ObjectiveType::Matar: return "matar";
    case ObjectiveType::Coletar: return "coletar";
    case ObjectiveType::Entregar: return "entregar";
    case ObjectiveType::Chegar: return "chegar";
    case ObjectiveType::Abrir: return "abrir";
    case ObjectiveType::Portal: return "portal";
    }
    return "falar";
}

// --- QuestDatabase -----------------------------------------------------------

bool QuestDatabase::loadDirectory(const std::string& dirPath, std::vector<std::string>* errors) {
    std::error_code ec;
    const fs::path dir = pathFromUtf8(dirPath);
    if (!fs::is_directory(dir, ec)) {
        if (errors) errors->push_back("pasta de missões não encontrada: " + dirPath);
        return false;
    }
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    bool ok = true;
    for (const auto& f : files) ok = loadFile(pathToUtf8(f), errors) && ok;
    return ok;
}

bool QuestDatabase::loadFile(const std::string& path, std::vector<std::string>* errors) {
    Json root;
    std::string err;
    if (!loadJsonFile(path, root, &err)) {
        if (errors) errors->push_back(err);
        return false;
    }
    return loadFromJson(root, errors, path);
}

bool QuestDatabase::loadFromJson(const Json& root, std::vector<std::string>* errors, const std::string& origem) {
    bool ok = true;
    auto erro = [&](const std::string& msg) {
        ok = false;
        if (errors) errors->push_back((origem.empty() ? "" : origem + ": ") + msg);
    };
    std::vector<const Json*> itens;
    if (root.is_object() && root.contains("missoes")) {
        for (const Json& m : root["missoes"]) itens.push_back(&m);
    } else {
        itens.push_back(&root);
    }
    for (const Json* m : itens) {
        try {
            QuestDef d = parseQuest(*m);
            if (find(d.id)) {
                erro("missão duplicada: " + d.id);
                continue;
            }
            missoes_.push_back(std::move(d));
        } catch (const std::exception& e) {
            erro(std::string("missão inválida (") + (m->is_object() ? m->value("id", "?") : "?") + "): " + e.what());
        }
    }
    return ok;
}

const QuestDef* QuestDatabase::find(const std::string& id) const {
    for (const QuestDef& d : missoes_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

std::set<std::string> QuestDatabase::definedFlags() const {
    std::set<std::string> out;
    for (const QuestDef& d : missoes_) {
        out.insert(d.aoIniciar.begin(), d.aoIniciar.end());
        out.insert(d.recompensa.flags.begin(), d.recompensa.flags.end());
        out.insert(d.aoFalhar.begin(), d.aoFalhar.end());
    }
    return out;
}

// --- QuestLog ------------------------------------------------------------------

void QuestLog::clear() {
    estados_.clear();
    rastreada_.clear();
    eventos_.clear();
    pagamentos_.clear();
}

QuestStatus QuestLog::status(const std::string& id) const {
    const auto it = estados_.find(id);
    return it == estados_.end() ? QuestStatus::NaoIniciada : it->second.status;
}

const QuestState* QuestLog::state(const std::string& id) const {
    const auto it = estados_.find(id);
    return it == estados_.end() ? nullptr : &it->second;
}

bool QuestLog::requirementsMet(const QuestDef& def) const {
    const QuestRequirements& r = def.requisitos;
    const int nivel = env_.nivel ? env_.nivel() : 1;
    if (nivel < r.nivelMin) return false;
    for (const std::string& f : r.flags) {
        if (!env_.flags || !env_.flags->count(f)) return false;
    }
    for (const std::string& f : r.semFlags) {
        if (env_.flags && env_.flags->count(f)) return false;
    }
    for (const std::string& m : r.concluidas) {
        if (!completed(m)) return false;
    }
    for (const QuestReputation& p : r.reputacao) {
        if ((env_.reputacao ? env_.reputacao(p.faccao) : 0) < p.min) return false;
    }
    return true;
}

bool QuestLog::available(const std::string& id) const {
    const QuestDef* d = db_ ? db_->find(id) : nullptr;
    return d && status(id) == QuestStatus::NaoIniciada && requirementsMet(*d);
}

bool QuestLog::objectiveDone(const QuestDef& def, const QuestState& st, size_t i) const {
    return i < st.progresso.size() && st.progresso[i] >= def.objetivos[i].quantidade;
}

bool QuestLog::allDone(const QuestDef& def, const QuestState& st) const {
    for (size_t i = 0; i < def.objetivos.size(); ++i) {
        if (!def.objetivos[i].opcional && !objectiveDone(def, st, i)) return false;
    }
    return true;
}

bool QuestLog::ready(const std::string& id) const {
    const QuestDef* d = db_ ? db_->find(id) : nullptr;
    const QuestState* st = state(id);
    return d && st && st->status == QuestStatus::Ativa && allDone(*d, *st);
}

std::vector<std::string> QuestLog::availableIds() const {
    std::vector<std::string> out;
    if (!db_) return out;
    for (const QuestDef& d : db_->all()) {
        if (available(d.id)) out.push_back(d.id);
    }
    return out;
}

std::vector<std::string> QuestLog::activeIds() const {
    std::vector<std::string> out;
    if (!db_) return out;
    for (const QuestDef& d : db_->all()) {
        if (active(d.id)) out.push_back(d.id);
    }
    return out;
}

std::vector<int> QuestLog::currentObjectives(const std::string& id) const {
    std::vector<int> out;
    const QuestDef* d = db_ ? db_->find(id) : nullptr;
    const QuestState* st = state(id);
    if (!d || !st || st->status != QuestStatus::Ativa) return out;
    bool achouObrigatorio = false;
    for (size_t i = 0; i < d->objetivos.size(); ++i) {
        if (objectiveDone(*d, *st, i)) continue;
        if (d->objetivos[i].opcional || !d->sequencial) {
            out.push_back(static_cast<int>(i));
        } else if (!achouObrigatorio) {
            achouObrigatorio = true;
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

QuestState& QuestLog::ensure(const QuestDef& def) {
    QuestState& st = estados_[def.id];
    st.progresso.resize(def.objetivos.size(), 0);
    return st;
}

void QuestLog::setFlags(const std::vector<std::string>& fs) {
    if (!env_.flags) return;
    for (const std::string& f : fs) env_.flags->insert(f);
}

void QuestLog::track(const std::string& id) {
    if (active(id)) rastreada_ = id;
}

bool QuestLog::start(const std::string& id) {
    if (!available(id)) return false;
    const QuestDef& d = *db_->find(id);
    QuestState& st = ensure(d);
    st.status = QuestStatus::Ativa;
    std::fill(st.progresso.begin(), st.progresso.end(), 0);
    setFlags(d.aoIniciar);
    rastreada_ = id;
    eventos_.push_back({QuestEvent::Tipo::Iniciada, id, -1});
    return true;
}

void QuestLog::finish(const QuestDef& def, QuestState& st) {
    st.status = QuestStatus::Concluida;
    setFlags(def.recompensa.flags);
    pagamentos_.push_back({def.id, def.titulo, def.tipo, def.recompensa});
    eventos_.push_back({QuestEvent::Tipo::Concluida, def.id, -1});
    if (rastreada_ == def.id) {
        rastreada_.clear();
        for (const std::string& a : activeIds()) rastreada_ = a;
    }
}

bool QuestLog::complete(const std::string& id) {
    if (!ready(id)) return false;
    finish(*db_->find(id), estados_[id]);
    return true;
}

bool QuestLog::fail(const std::string& id) {
    const QuestDef* d = db_ ? db_->find(id) : nullptr;
    if (!d || !active(id)) return false;
    estados_[id].status = QuestStatus::Falha;
    setFlags(d->aoFalhar);
    eventos_.push_back({QuestEvent::Tipo::Falhou, id, -1});
    if (rastreada_ == id) {
        rastreada_.clear();
        for (const std::string& a : activeIds()) rastreada_ = a;
    }
    return true;
}

void QuestLog::apply(const QuestDef& def, QuestState& st, const std::function<void(QuestState&)>& f) {
    const std::vector<int> antes = st.progresso;
    const bool eraPronta = allDone(def, st);
    f(st);
    for (size_t i = 0; i < st.progresso.size() && i < antes.size(); ++i) {
        if (st.progresso[i] == antes[i]) continue;
        const bool feito = objectiveDone(def, st, i);
        const bool jaEra = antes[i] >= def.objetivos[i].quantidade;
        if (feito && !jaEra) eventos_.push_back({QuestEvent::Tipo::ObjetivoCompleto, def.id, static_cast<int>(i)});
        else if (!feito) eventos_.push_back({QuestEvent::Tipo::Progresso, def.id, static_cast<int>(i)});
    }
    if (!eraPronta && allDone(def, st)) {
        if (def.entrega.empty()) finish(def, st);
        else eventos_.push_back({QuestEvent::Tipo::ProntaParaEntrega, def.id, -1});
    }
}

void QuestLog::onTalk(const std::string& npcId) {
    if (!db_) return;
    for (const QuestDef& d : db_->all()) {
        if (!active(d.id)) continue;
        QuestState& st = ensure(d);
        apply(d, st, [&](QuestState& s) {
            // Repete: concluir um objetivo pode liberar o próximo (falar e depois entregar ao mesmo NPC).
            for (size_t volta = 0; volta < d.objetivos.size(); ++volta) {
                bool mudou = false;
                for (int i : currentObjectives(d.id)) {
                    const QuestObjective& o = d.objetivos[static_cast<size_t>(i)];
                    int& prog = s.progresso[static_cast<size_t>(i)];
                    if (o.tipo == ObjectiveType::Falar && o.alvo == npcId) {
                        prog = 1;
                        mudou = true;
                    } else if (o.tipo == ObjectiveType::Entregar && o.npc == npcId) {
                        const int tem = env_.contarItem ? env_.contarItem(o.alvo) : 0;
                        if (tem >= o.quantidade) {
                            if (env_.removerItem) env_.removerItem(o.alvo, o.quantidade);
                            prog = o.quantidade;
                            mudou = true;
                        }
                    }
                }
                if (!mudou) break;
            }
        });
    }
}

void QuestLog::onKill(const std::string& mobId) {
    if (!db_) return;
    for (const QuestDef& d : db_->all()) {
        if (!active(d.id)) continue;
        QuestState& st = ensure(d);
        apply(d, st, [&](QuestState& s) {
            for (int i : currentObjectives(d.id)) {
                const QuestObjective& o = d.objetivos[static_cast<size_t>(i)];
                if (o.tipo == ObjectiveType::Matar && o.alvo == mobId) {
                    int& prog = s.progresso[static_cast<size_t>(i)];
                    prog = std::min(o.quantidade, prog + 1);
                }
            }
        });
    }
}

void QuestLog::onOpen(const std::string& tela) {
    if (!db_) return;
    for (const QuestDef& d : db_->all()) {
        if (!active(d.id)) continue;
        apply(d, ensure(d), [&](QuestState& s) {
            for (int i : currentObjectives(d.id)) {
                const QuestObjective& o = d.objetivos[static_cast<size_t>(i)];
                if (o.tipo == ObjectiveType::Abrir && o.alvo == tela) s.progresso[static_cast<size_t>(i)] = 1;
            }
        });
    }
}

void QuestLog::refresh(const std::string& distritoId, float x, float z) {
    if (!db_) return;
    for (const QuestDef& d : db_->all()) {
        if (!active(d.id)) continue;
        if (env_.flags) {
            const bool falhou = std::any_of(d.falhaSeFlag.begin(), d.falhaSeFlag.end(),
                                            [&](const std::string& f) { return env_.flags->count(f) > 0; });
            if (falhou) {
                fail(d.id);
                continue;
            }
        }
        QuestState& st = ensure(d);
        apply(d, st, [&](QuestState& s) {
            for (int i : currentObjectives(d.id)) {
                const QuestObjective& o = d.objetivos[static_cast<size_t>(i)];
                int& prog = s.progresso[static_cast<size_t>(i)];
                if (o.tipo == ObjectiveType::Coletar && env_.contarItem) {
                    prog = std::clamp(env_.contarItem(o.alvo), 0, o.quantidade);
                } else if (o.tipo == ObjectiveType::Chegar) {
                    const bool noDistrito = !o.alvo.empty() &&
                                            (o.alvo == distritoId || (env_.naArea && env_.naArea(o.alvo)));
                    const float dx = x - o.x;
                    const float dz = z - o.z;
                    const bool naPosicao = o.temPosicao && dx * dx + dz * dz <= o.raio * o.raio;
                    if (noDistrito || naPosicao) prog = 1;
                } else if (o.tipo == ObjectiveType::Portal && env_.portalPerto) {
                    if (env_.portalPerto(o.alvo, o.raio)) prog = 1;
                }
            }
        });
    }
}

std::vector<QuestEvent> QuestLog::takeEvents() {
    std::vector<QuestEvent> out;
    out.swap(eventos_);
    return out;
}

std::vector<QuestPayout> QuestLog::takePayouts() {
    std::vector<QuestPayout> out;
    out.swap(pagamentos_);
    return out;
}

Json QuestLog::toJson() const {
    Json estados = Json::object();
    for (const auto& [id, st] : estados_) {
        if (st.status == QuestStatus::NaoIniciada) continue;
        estados[id] = {{"status", questStatusName(st.status)}, {"progresso", st.progresso}};
    }
    return {{"estados", estados}, {"rastreada", rastreada_}};
}

void QuestLog::fromJson(const Json& j) {
    clear();
    if (!j.is_object() || !j.contains("estados") || !j["estados"].is_object()) return;
    for (const auto& [id, v] : j["estados"].items()) {
        const QuestDef* d = db_ ? db_->find(id) : nullptr;
        if (!d || !v.is_object()) continue;  // missão removida dos dados: ignora
        QuestState st;
        const std::string s = v.value("status", "nao_iniciada");
        if (s == "ativa") st.status = QuestStatus::Ativa;
        else if (s == "concluida") st.status = QuestStatus::Concluida;
        else if (s == "falha") st.status = QuestStatus::Falha;
        else continue;
        if (v.contains("progresso") && v["progresso"].is_array()) {
            for (const Json& n : v["progresso"]) st.progresso.push_back(n.is_number_integer() ? n.get<int>() : 0);
        }
        st.progresso.resize(d->objetivos.size(), 0);
        estados_[id] = std::move(st);
    }
    const std::string r = j.value("rastreada", "");
    if (active(r)) rastreada_ = r;
    else for (const std::string& a : activeIds()) rastreada_ = a;
}

} // namespace warlock
