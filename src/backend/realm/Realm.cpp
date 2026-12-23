#include "realm/Realm.hpp"

#include <algorithm>
#include <exception>

namespace warlock {
namespace {

void setError(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

std::string portalKey(const std::string& mundo, int portal) { return mundo + ":" + std::to_string(portal); }

} // namespace

// --- RealmDatabase -------------------------------------------------------------
bool RealmDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool RealmDatabase::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<RealmDef> lidos;
        for (const Json& j : root.at("mundos")) {
            RealmDef m;
            m.id = j.at("id").get<std::string>();
            m.nome = j.value("nome", m.id);
            m.subtitulo = j.value("subtitulo", "");
            m.gerador = j.value("gerador", m.gerador);
            m.arquivo = j.value("arquivo", "");
            m.seed = j.value("seed", static_cast<uint64_t>(0));
            m.lore = j.value("lore", "");
            m.destino = j.value("portais_levam_a", "");
            if (j.contains("chegada")) {
                m.chegada.titulo = j["chegada"].value("titulo", m.nome);
                m.chegada.texto = j["chegada"].value("texto", "");
            }
            if (j.contains("carregando") && j["carregando"].is_array()) {
                for (const Json& t : j["carregando"]) {
                    if (t.is_string()) m.carregando.push_back(t.get<std::string>());
                }
            }
            if (j.contains("ambiente") && j["ambiente"].is_object()) {
                m.temAmbiente = true;
                m.ambiente = parseAmbience(j["ambiente"]);
            }
            if (m.gerador != "cidade" && m.gerador != "eldoria") {
                setError(err, "mundos.json: gerador desconhecido em '" + m.id + "': " + m.gerador);
                return false;
            }
            if (m.gerador == "eldoria" && m.arquivo.empty()) {
                setError(err, "mundos.json: '" + m.id + "' usa o gerador eldoria sem 'arquivo'");
                return false;
            }
            for (const RealmDef& o : lidos) {
                if (o.id == m.id) {
                    setError(err, "mundos.json: id repetido: " + m.id);
                    return false;
                }
            }
            lidos.push_back(std::move(m));
        }
        if (lidos.empty()) {
            setError(err, "mundos.json não tem mundos");
            return false;
        }
        // Destinos precisam existir e não podem apontar para o próprio mundo.
        for (const RealmDef& m : lidos) {
            if (m.destino.empty()) continue;
            const bool existe = std::any_of(lidos.begin(), lidos.end(),
                                            [&](const RealmDef& o) { return o.id == m.destino; });
            if (!existe || m.destino == m.id) {
                setError(err, "mundos.json: '" + m.id + "' tem destino inválido: " + m.destino);
                return false;
            }
        }
        std::string inicial = root.value("mundo_inicial", lidos.front().id);
        if (std::none_of(lidos.begin(), lidos.end(), [&](const RealmDef& o) { return o.id == inicial; })) {
            setError(err, "mundos.json: mundo_inicial desconhecido: " + inicial);
            return false;
        }

        RealmRules r;
        if (root.contains("regras")) {
            const Json& g = root["regras"];
            r.raioPortal = std::max(0.5f, g.value("raio_portal", r.raioPortal));
            r.distanciaChegada = std::max(1.0f, g.value("distancia_chegada", r.distanciaChegada));
            r.duracaoSaida = std::max(0.0f, g.value("duracao_saida", r.duracaoSaida));
            r.duracaoCarregando = std::max(0.0f, g.value("duracao_carregando", r.duracaoCarregando));
            r.duracaoChegada = std::max(0.0f, g.value("duracao_chegada", r.duracaoChegada));
            r.montariasAtravessam = g.value("montarias_atravessam", r.montariasAtravessam);
            r.veiculosAtravessam = g.value("veiculos_atravessam", r.veiculosAtravessam);
        }
        RealmTexts t;
        if (root.contains("textos")) {
            const Json& x = root["textos"];
            t.promptAtravessar = x.value("prompt_atravessar", t.promptAtravessar);
            t.promptVoltar = x.value("prompt_voltar", t.promptVoltar);
            t.carregando = x.value("carregando", t.carregando);
            t.descoberta = x.value("descoberta", t.descoberta);
            t.veiculoFica = x.value("veiculo_fica", t.veiculoFica);
            t.glossarioRotulo = x.value("glossario_rotulo", t.glossarioRotulo);
            t.glossarioVisitado = x.value("glossario_visitado", t.glossarioVisitado);
            t.glossarioNaoVisitado = x.value("glossario_nao_visitado", t.glossarioNaoVisitado);
        }
        mundos_ = std::move(lidos);
        inicial_ = std::move(inicial);
        regras_ = r;
        textos_ = std::move(t);
        return true;
    } catch (const std::exception& e) {
        setError(err, std::string("mundos.json inválido: ") + e.what());
        return false;
    }
}

const RealmDef* RealmDatabase::find(const std::string& id) const {
    for (const RealmDef& m : mundos_) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

const RealmDef* RealmDatabase::findOrInitial(const std::string& id) const {
    if (const RealmDef* m = find(id)) return m;
    return find(inicial_);
}

const RealmDef* RealmDatabase::findByLore(const std::string& loreId) const {
    if (loreId.empty()) return nullptr;
    for (const RealmDef& m : mundos_) {
        if (m.lore == loreId) return &m;
    }
    return nullptr;
}

// --- RealmTravel ---------------------------------------------------------------
void RealmTravel::reset(const std::string& mundoInicial) {
    *this = RealmTravel{};
    atual_ = mundoInicial;
    visitados_.insert(mundoInicial);
}

bool RealmTravel::begin(const std::string& destino, const RealmRules& regras, bool mesmoMundo) {
    if (traveling() || destino.empty() || (destino == atual_ && !mesmoMundo)) return false;
    destino_ = destino;
    mesmoMundo_ = destino == atual_;
    durSaida_ = regras.duracaoSaida;
    durCarregando_ = regras.duracaoCarregando;
    durChegada_ = regras.duracaoChegada;
    fase_ = TravelPhase::Saindo;
    tempo_ = 0.0f;
    return true;
}

TravelStep RealmTravel::update(float dt) {
    if (fase_ == TravelPhase::Nenhuma) return TravelStep::Nada;
    tempo_ += std::max(0.0f, dt);
    switch (fase_) {
    case TravelPhase::Saindo:
        if (tempo_ < durSaida_) return TravelStep::Nada;
        // Troca o mundo no começo do carregamento: o carregamento real acontece
        // atrás da tela opaca.
        fase_ = TravelPhase::Carregando;
        tempo_ = 0.0f;
        atual_ = destino_;
        visitados_.insert(atual_);
        return TravelStep::Trocar;
    case TravelPhase::Carregando:
        if (tempo_ >= durCarregando_) {
            fase_ = TravelPhase::Chegando;
            tempo_ = 0.0f;
        }
        return TravelStep::Nada;
    case TravelPhase::Chegando:
        if (tempo_ < durChegada_) return TravelStep::Nada;
        fase_ = TravelPhase::Nenhuma;
        tempo_ = 0.0f;
        destino_.clear();
        mesmoMundo_ = false;
        return TravelStep::Terminou;
    case TravelPhase::Nenhuma:
        break;
    }
    return TravelStep::Nada;
}

float RealmTravel::phaseProgress() const {
    float d = 0.0f;
    switch (fase_) {
    case TravelPhase::Saindo: d = durSaida_; break;
    case TravelPhase::Carregando: d = durCarregando_; break;
    case TravelPhase::Chegando: d = durChegada_; break;
    case TravelPhase::Nenhuma: return 0.0f;
    }
    return d <= 0.0f ? 1.0f : clampf(tempo_ / d, 0.0f, 1.0f);
}

float RealmTravel::overlay() const {
    switch (fase_) {
    case TravelPhase::Saindo: return phaseProgress();
    case TravelPhase::Carregando: return 1.0f;
    case TravelPhase::Chegando: return 1.0f - phaseProgress();
    case TravelPhase::Nenhuma: break;
    }
    return 0.0f;
}

bool RealmTravel::discover(const std::string& mundo, int portal) {
    if (portal < 0) return false;
    return descobertos_.insert(portalKey(mundo, portal)).second;
}

bool RealmTravel::discovered(const std::string& mundo, int portal) const {
    return descobertos_.count(portalKey(mundo, portal)) > 0;
}

bool RealmTravel::markVisited(const std::string& mundo) {
    if (mundo.empty()) return false;
    return visitados_.insert(mundo).second;
}

Json RealmTravel::toJson() const {
    Json j = Json::object();
    j["atual"] = atual_;
    if (retorno_.valido) {
        j["retorno"] = {{"mundo", retorno_.mundo},
                        {"portal", retorno_.portal},
                        {"pos", writeVec3(retorno_.pos)},
                        {"yaw", retorno_.yaw}};
    }
    j["portais"] = Json(std::vector<std::string>(descobertos_.begin(), descobertos_.end()));
    j["visitados"] = Json(std::vector<std::string>(visitados_.begin(), visitados_.end()));
    return j;
}

void RealmTravel::fromJson(const Json& j, const RealmDatabase& db) {
    reset(db.initial());
    if (!j.is_object()) return;
    const std::string atual = j.value("atual", db.initial());
    if (db.find(atual)) atual_ = atual;
    visitados_.insert(atual_);
    if (j.contains("retorno") && j["retorno"].is_object()) {
        const Json& r = j["retorno"];
        ReturnPoint p;
        p.mundo = r.value("mundo", std::string());
        p.portal = r.value("portal", -1);
        p.pos = readVec3(r.value("pos", Json::array()), {});
        p.yaw = r.value("yaw", 0.0f);
        p.valido = db.find(p.mundo) != nullptr;
        if (p.valido) retorno_ = p;
    }
    auto lerLista = [](const Json& lista, std::set<std::string>& out) {
        if (!lista.is_array()) return;
        for (const Json& x : lista) {
            if (x.is_string()) out.insert(x.get<std::string>());
        }
    };
    if (j.contains("portais")) lerLista(j["portais"], descobertos_);
    if (j.contains("visitados")) lerLista(j["visitados"], visitados_);
}

// --- Funções puras -------------------------------------------------------------
int nearestPortal(const std::vector<Vec3>& portais, const Vec3& p, float raio) {
    int melhor = -1;
    float melhorDist = raio;
    for (size_t i = 0; i < portais.size(); ++i) {
        const float d = distanceXZ(portais[i], p);
        if (d <= melhorDist) {
            melhorDist = d;
            melhor = static_cast<int>(i);
        }
    }
    return melhor;
}

Vec3 arrivalPoint(const Vec3& portal, float yaw, float distancia) {
    const Vec3 frente = directionFromYaw(yaw);
    return {portal.x + frente.x * distancia, 0.0f, portal.z + frente.z * distancia};
}

float arrivalYaw(float portalYaw) { return portalYaw; }

} // namespace warlock
