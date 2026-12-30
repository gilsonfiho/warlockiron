#include "npc/Npc.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <utility>

namespace warlock {

const char* behaviorName(NpcBehavior b) {
    switch (b) {
    case NpcBehavior::Vagando: return "vagando";
    case NpcBehavior::Patrulha: return "patrulha";
    default: return "parado";
    }
}

bool parseBehavior(const std::string& s, NpcBehavior& out) {
    if (s == "parado") { out = NpcBehavior::Parado; return true; }
    if (s == "vagando") { out = NpcBehavior::Vagando; return true; }
    if (s == "patrulha") { out = NpcBehavior::Patrulha; return true; }
    return false;
}

const std::string& NpcBarks::para(Attitude a) const {
    switch (a) {
    case Attitude::Amigavel: return amigavel;
    case Attitude::Hostil: return hostil;
    default: return neutro;
    }
}

bool NpcDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

namespace {

NpcDef parseNpc(const Json& j) {
    NpcDef d;
    d.id = j.at("id").get<std::string>();
    d.nome = j.at("nome").get<std::string>();
    d.raca = j.at("raca").get<std::string>();
    d.modelo = j.value("modelo", "");
    d.faccao = j.value("faccao", "");
    d.distrito = j.value("distrito", "");
    d.mundo = j.value("mundo", d.mundo);  // [eldoria]
    d.descricao = j.value("descricao", "");
    d.roupa = j.value("roupa", "");  // [roupas]
    d.aura = j.value("aura", "");  // [arcano]
    const std::string comp = j.value("comportamento", "parado");
    if (!parseBehavior(comp, d.comportamento)) {
        throw std::runtime_error("comportamento desconhecido: " + comp);
    }
    if (j.contains("posicao")) {
        d.temPosicao = true;
        d.posicao = readVec3(j["posicao"]);
    }
    d.yaw = j.value("direcao_graus", 0.0f) * kPi / 180.0f;
    if (j.contains("perto_de")) {  // [eldoria] "perto_de": "vd_tavern_blue" ou {"modelo", "indice", "distancia": [min, max]}
        const Json& pd = j["perto_de"];
        if (pd.is_string()) {
            d.pertoDe = pd.get<std::string>();
        } else {
            d.pertoDe = pd.at("modelo").get<std::string>();
            d.pertoIndice = pd.value("indice", 0);
            if (pd.contains("distancia")) {
                d.pertoMin = pd["distancia"].at(0).get<float>();
                d.pertoMax = pd["distancia"].at(1).get<float>();
            }
        }
    }
    if (j.contains("interior")) {  // [interiores] "interior": {"id": "shopping", "ponto": "armas"}
        d.interior = j["interior"].at("id").get<std::string>();
        d.ponto = j["interior"].at("ponto").get<std::string>();
    }
    d.dialogo = j.value("dialogo", "");
    d.dialogoHostil = j.value("dialogo_hostil", "");

    if (j.contains("parametros")) {
        const Json& p = j["parametros"];
        d.raioVagar = p.value("raio", d.raioVagar);
        if (p.contains("espera")) {
            const Json& e = p["espera"];
            if (e.is_array() && e.size() >= 2) {
                d.esperaMin = e[0].get<float>();
                d.esperaMax = e[1].get<float>();
            } else {
                d.esperaMin = d.esperaMax = e.get<float>();
            }
        }
        if (p.contains("pontos")) {
            for (const Json& pt : p["pontos"]) d.patrulha.push_back(readVec3(pt));
        }
        const std::string modo = p.value("modo", "loop");
        if (modo != "loop" && modo != "vai_e_volta") {
            throw std::runtime_error("modo de patrulha desconhecido: " + modo);
        }
        d.patrulhaVaiEVolta = modo == "vai_e_volta";
        d.ritmo = clampf(p.value("ritmo", d.ritmo), 0.1f, 1.0f);
        d.olharJogador = p.value("olhar_jogador", d.olharJogador);
        d.distanciaOlhar = p.value("distancia_olhar", d.distanciaOlhar);
    }
    if (d.esperaMax < d.esperaMin) std::swap(d.esperaMin, d.esperaMax);
    if (d.comportamento == NpcBehavior::Patrulha && d.patrulha.size() < 2) {
        throw std::runtime_error("patrulha precisa de ao menos 2 pontos em parametros.pontos");
    }
    if (j.contains("falas")) {
        const Json& f = j["falas"];
        d.falas.amigavel = f.value("amigavel", "");
        d.falas.neutro = f.value("neutro", "");
        d.falas.hostil = f.value("hostil", "");
    }
    return d;
}

} // namespace

bool NpcDatabase::loadFromJson(const Json& root, std::string* err) {
    std::vector<NpcDef> lista;
    std::set<std::string> ids;
    std::string atual = "?";
    try {
        for (const Json& j : root.at("npcs")) {
            atual = j.value("id", std::string("?"));
            NpcDef d = parseNpc(j);
            if (!ids.insert(d.id).second) throw std::runtime_error("id repetido");
            lista.push_back(std::move(d));
        }
    } catch (const std::exception& e) {
        if (err) *err = "npcs.json inválido (npc '" + atual + "'): " + e.what();
        return false;
    }
    npcs_ = std::move(lista);
    return true;
}

const NpcDef* NpcDatabase::find(const std::string& id) const {
    for (const auto& n : npcs_) {
        if (n.id == id) return &n;
    }
    return nullptr;
}

} // namespace warlock
