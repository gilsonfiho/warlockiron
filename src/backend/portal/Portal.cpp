#include "portal/Portal.hpp"

#include <algorithm>
#include <cmath>

#include "core/Random.hpp"

namespace warlock {
namespace {

void setError(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

uint64_t hashText(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    return h;
}

bool parseRgb(const std::string& hex, Rgb& out) {
    if (hex.size() != 7 || hex[0] != '#') return false;
    try {
        const unsigned long v = std::stoul(hex.substr(1), nullptr, 16);
        out = Rgb{static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                  static_cast<uint8_t>(v & 0xFF)};
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

const char* portalStateId(PortalState s) {
    switch (s) {
    case PortalState::Estavel: return "estavel";
    case PortalState::Instavel: return "instavel";
    case PortalState::Selado: return "selado";
    }
    return "estavel";
}

bool portalStateFromId(const std::string& id, PortalState& out) {
    for (PortalState s : {PortalState::Estavel, PortalState::Instavel, PortalState::Selado}) {
        if (id == portalStateId(s)) {
            out = s;
            return true;
        }
    }
    return false;
}

std::string portalId(const std::string& mundo, int indice) { return mundo + ":" + std::to_string(indice); }

// --- PortalDefs ----------------------------------------------------------------
bool PortalDefs::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool PortalDefs::loadFromJson(const Json& root, std::string* err) {
    try {
        PortalRules r;
        if (root.contains("regras")) {
            const Json& j = root["regras"];
            r.raioDescoberta = j.value("raio_descoberta", r.raioDescoberta);
            r.raioSom = j.value("raio_som", r.raioSom);
            r.custoBase = j.value("custo_base", r.custoBase);
            r.custoPorMetro = j.value("custo_por_metro", r.custoPorMetro);
            r.custoEntreMundos = j.value("custo_entre_mundos", r.custoEntreMundos);
            r.custoMaximo = j.value("custo_maximo", r.custoMaximo);
            r.custoInstavel = j.value("custo_travessia_instavel", r.custoInstavel);
        }
        if (r.raioDescoberta <= 0.0f || r.custoMaximo < 0.0f || r.custoBase < 0.0f) {
            setError(err, "portais.json: regras com valores inválidos");
            return false;
        }
        PortalStateDef estados[3];
        for (PortalState s : {PortalState::Estavel, PortalState::Instavel, PortalState::Selado}) {
            PortalStateDef d;
            d.estado = s;
            d.rotulo = portalStateId(s);
            d.teleporte = s == PortalState::Estavel;
            d.atravessa = s != PortalState::Selado;
            if (root.contains("estados") && root["estados"].contains(portalStateId(s))) {
                const Json& j = root["estados"][portalStateId(s)];
                d.rotulo = j.value("rotulo", d.rotulo);
                d.cor = j.value("cor", std::string());
                d.pulso = std::clamp(j.value("pulso", 0.0f), 0.0f, 1.0f);
                d.teleporte = j.value("teleporte", d.teleporte);
                d.atravessa = j.value("atravessa", d.atravessa);
                Rgb tmp;
                if (!d.cor.empty() && !parseRgb(d.cor, tmp)) {
                    setError(err, std::string("portais.json: cor inválida em estados.") + portalStateId(s));
                    return false;
                }
            }
            estados[static_cast<size_t>(s)] = d;
        }
        std::map<std::string, PortalWorldRule> mundos;
        if (root.contains("mundos")) {
            for (auto it = root["mundos"].begin(); it != root["mundos"].end(); ++it) {
                if (!it.value().is_object()) continue;
                const Json& j = it.value();
                PortalWorldRule w;
                w.estaveisMinimos = std::max(0, j.value("estaveis_minimos", w.estaveisMinimos));
                w.chanceInstavel = std::clamp(j.value("chance_instavel", 0.0f), 0.0f, 1.0f);
                w.chanceSelado = std::clamp(j.value("chance_selado", 0.0f), 0.0f, 1.0f);
                if (j.contains("fixos") && j["fixos"].is_object()) {
                    for (auto f = j["fixos"].begin(); f != j["fixos"].end(); ++f) {
                        PortalState s;
                        if (!f.value().is_string() || !portalStateFromId(f.value().get<std::string>(), s)) {
                            setError(err, "portais.json: estado desconhecido em mundos." + it.key() + ".fixos." + f.key());
                            return false;
                        }
                        w.fixos[std::stoi(f.key())] = s;
                    }
                }
                if (j.contains("nomes") && j["nomes"].is_object()) {
                    for (auto f = j["nomes"].begin(); f != j["nomes"].end(); ++f) {
                        if (f.value().is_string()) w.nomes[std::stoi(f.key())] = f.value().get<std::string>();
                    }
                }
                mundos[it.key()] = w;
            }
        }
        PortalSounds sons;
        if (root.contains("sons")) {
            const Json& j = root["sons"];
            sons.descoberta = j.value("descoberta", sons.descoberta);
            sons.atravessar = j.value("atravessar", sons.atravessar);
            sons.instavel = j.value("instavel", sons.instavel);
            sons.negado = j.value("negado", sons.negado);
            sons.menu = j.value("menu", sons.menu);
        }
        PortalTexts t;
        if (root.contains("textos")) {
            const Json& j = root["textos"];
            t.descoberta = j.value("descoberta", t.descoberta);
            t.promptSelado = j.value("prompt_selado", t.promptSelado);
            t.menuTitulo = j.value("menu_titulo", t.menuTitulo);
            t.menuAtravessar = j.value("menu_atravessar", t.menuAtravessar);
            t.menuDica = j.value("menu_dica", t.menuDica);
            t.semEnergia = j.value("sem_energia", t.semEnergia);
            t.origemInstavel = j.value("origem_instavel", t.origemInstavel);
            t.selado = j.value("selado", t.selado);
            t.gasto = j.value("gasto", t.gasto);
        }
        regras_ = r;
        sons_ = sons;
        textos_ = t;
        for (int i = 0; i < 3; ++i) estados_[i] = estados[i];
        mundos_ = std::move(mundos);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("portais.json: ") + e.what());
        return false;
    }
}

const PortalWorldRule& PortalDefs::worldRule(const std::string& mundo) const {
    const auto it = mundos_.find(mundo);
    return it == mundos_.end() ? padrao_ : it->second;
}

PortalState PortalDefs::stateFor(const std::string& mundo, int indice, uint64_t seed) const {
    const PortalWorldRule& w = worldRule(mundo);
    if (const auto f = w.fixos.find(indice); f != w.fixos.end()) return f->second;
    if (indice < w.estaveisMinimos) return PortalState::Estavel;
    Random rng(seed ^ (hashText(mundo) * 0x9E3779B97F4A7C15ull) ^ (static_cast<uint64_t>(indice + 1) * 0xBF58476D1CE4E5B9ull));
    const float x = rng.nextFloat();
    if (x < w.chanceSelado) return PortalState::Selado;
    if (x < w.chanceSelado + w.chanceInstavel) return PortalState::Instavel;
    return PortalState::Estavel;
}

// --- Montagem e aparência -----------------------------------------------------
std::vector<PortalInfo> buildPortalInfos(const PortalDefs& defs, const std::string& mundo, uint64_t seed,
                                         const std::vector<Portal>& portais,
                                         const std::vector<std::string>& distritos) {
    std::vector<PortalInfo> out;
    const PortalWorldRule& w = defs.worldRule(mundo);
    for (size_t i = 0; i < portais.size(); ++i) {
        const Portal& p = portais[i];
        PortalInfo info;
        info.mundo = mundo;
        info.indice = static_cast<int>(i);
        info.id = portalId(mundo, info.indice);
        info.pos = p.pos;
        info.yaw = p.yaw;
        if (p.distrito >= 0 && p.distrito < static_cast<int>(distritos.size())) {
            info.distrito = distritos[static_cast<size_t>(p.distrito)];
        }
        info.estado = defs.stateFor(mundo, info.indice, seed);
        if (const auto n = w.nomes.find(info.indice); n != w.nomes.end()) info.nome = n->second;
        else info.nome = info.distrito.empty() ? "Portal " + std::to_string(i + 1)
                                               : "Portal " + info.distrito + " " + std::to_string(i + 1);
        out.push_back(std::move(info));
    }
    return out;
}

void applyPortalLook(const PortalDefs& defs, const PortalInfo& info, Portal& visual) {
    const PortalStateDef& d = defs.state(info.estado);
    Rgb cor;
    if (!d.cor.empty() && parseRgb(d.cor, cor)) {
        visual.corA = cor;
        visual.corB = Rgb{static_cast<uint8_t>(cor.r / 2 + 100), static_cast<uint8_t>(cor.g / 2 + 100),
                          static_cast<uint8_t>(cor.b / 2 + 100)};
    }
    visual.instavel = d.pulso;
    visual.selado = info.estado == PortalState::Selado;
}

// --- Rede -----------------------------------------------------------------------
void PortalNetwork::setRealm(const std::string& mundo, std::vector<PortalInfo> portais) {
    mundos_[mundo] = std::move(portais);
}

const std::vector<PortalInfo>& PortalNetwork::realm(const std::string& mundo) const {
    static const std::vector<PortalInfo> vazio;
    const auto it = mundos_.find(mundo);
    return it == mundos_.end() ? vazio : it->second;
}

const PortalInfo* PortalNetwork::find(const std::string& mundo, int indice) const {
    const auto& v = realm(mundo);
    return indice >= 0 && indice < static_cast<int>(v.size()) ? &v[static_cast<size_t>(indice)] : nullptr;
}

const PortalInfo* PortalNetwork::find(const std::string& id) const {
    const size_t c = id.rfind(':');
    if (c == std::string::npos || c + 1 >= id.size()) return nullptr;
    int idx = 0;
    try {
        idx = std::stoi(id.substr(c + 1));
    } catch (...) {
        return nullptr;
    }
    return find(id.substr(0, c), idx);
}

std::vector<const PortalInfo*> PortalNetwork::all() const {
    std::vector<const PortalInfo*> out;
    for (const auto& kv : mundos_) {
        for (const PortalInfo& p : kv.second) out.push_back(&p);
    }
    return out;
}

// --- Viagem ----------------------------------------------------------------------
float travelCost(const PortalDefs& defs, const PortalInfo& de, const PortalInfo& para) {
    if (de.id == para.id) return 0.0f;
    const PortalRules& r = defs.rules();
    float c = r.custoBase;
    if (de.mundo != para.mundo) c += r.custoEntreMundos;
    else c += r.custoPorMetro * distanceXZ(de.pos, para.pos);
    return std::min(std::ceil(c), r.custoMaximo);
}

float crossCost(const PortalDefs& defs, const PortalInfo& origem) {
    return origem.estado == PortalState::Instavel ? defs.rules().custoInstavel : 0.0f;
}

bool canCross(const PortalDefs& defs, const PortalInfo& origem) { return defs.state(origem.estado).atravessa; }

TravelCheck checkFastTravel(const PortalDefs& defs, const PortalNetwork& rede, const RealmTravel& viagem,
                            const std::string& origemId, const std::string& destinoId, float energia) {
    const PortalInfo* o = rede.find(origemId);
    if (!o) return TravelCheck::SemOrigem;
    const PortalInfo* d = rede.find(destinoId);
    if (!d) return TravelCheck::DestinoDesconhecido;
    if (o->id == d->id) return TravelCheck::MesmoPortal;
    if (!defs.state(o->estado).teleporte) {
        return o->estado == PortalState::Selado ? TravelCheck::OrigemSelado : TravelCheck::OrigemInstavel;
    }
    if (!viagem.discovered(d->mundo, d->indice)) return TravelCheck::DestinoNaoDescoberto;
    if (!defs.state(d->estado).teleporte) {
        return d->estado == PortalState::Selado ? TravelCheck::DestinoSelado : TravelCheck::DestinoInstavel;
    }
    if (energia < travelCost(defs, *o, *d)) return TravelCheck::SemEnergia;
    return TravelCheck::Ok;
}

std::vector<TravelOption> fastTravelOptions(const PortalDefs& defs, const PortalNetwork& rede,
                                            const RealmTravel& viagem, const std::string& origemId, float energia) {
    std::vector<TravelOption> out;
    const PortalInfo* o = rede.find(origemId);
    if (!o) return out;
    for (const PortalInfo* d : rede.all()) {
        if (d->id == o->id || !viagem.discovered(d->mundo, d->indice)) continue;
        if (!defs.state(d->estado).teleporte) continue;
        TravelOption opt;
        opt.destino = d;
        opt.custo = travelCost(defs, *o, *d);
        opt.estado = checkFastTravel(defs, rede, viagem, origemId, d->id, energia);
        out.push_back(opt);
    }
    std::sort(out.begin(), out.end(), [&](const TravelOption& a, const TravelOption& b) {
        const bool am = a.destino->mundo == o->mundo, bm = b.destino->mundo == o->mundo;
        if (am != bm) return am;
        return a.custo != b.custo ? a.custo < b.custo : a.destino->id < b.destino->id;
    });
    return out;
}

const char* travelCheckText(const PortalTexts& t, TravelCheck c) {
    switch (c) {
    case TravelCheck::SemEnergia: return t.semEnergia.c_str();
    case TravelCheck::OrigemInstavel: return t.origemInstavel.c_str();
    case TravelCheck::OrigemSelado:
    case TravelCheck::DestinoSelado: return t.selado.c_str();
    default: return "";
    }
}

} // namespace warlock
