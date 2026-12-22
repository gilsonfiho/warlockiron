#include "fauna/Fauna.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace warlock {

const char* faunaBehaviorName(FaunaBehavior b) {
    switch (b) {
    case FaunaBehavior::Pacifico: return "pacifico";
    case FaunaBehavior::Neutro: return "neutro";
    case FaunaBehavior::Territorial: return "territorial";
    case FaunaBehavior::Hostil: return "hostil";
    }
    return "pacifico";
}

const char* faunaBehaviorLabel(FaunaBehavior b) {
    switch (b) {
    case FaunaBehavior::Pacifico: return "Pacífico";
    case FaunaBehavior::Neutro: return "Neutro";
    case FaunaBehavior::Territorial: return "Territorial";
    case FaunaBehavior::Hostil: return "Hostil";
    }
    return "Pacífico";
}

bool parseFaunaBehavior(const std::string& s, FaunaBehavior& out) {
    if (s == "pacifico") { out = FaunaBehavior::Pacifico; return true; }
    if (s == "neutro") { out = FaunaBehavior::Neutro; return true; }
    if (s == "territorial") { out = FaunaBehavior::Territorial; return true; }
    if (s == "hostil") { out = FaunaBehavior::Hostil; return true; }
    return false;
}

bool FaunaSpec::aparece(const std::string& luaId) const {
    return luas.empty() || std::find(luas.begin(), luas.end(), luaId) != luas.end();
}

int LunarCycle::indiceEm(float t) const {
    if (luas.empty() || duracao <= 0.0f) return 0;
    const long passo = static_cast<long>(std::floor(std::max(0.0f, t) / duracao));
    return static_cast<int>(passo % static_cast<long>(luas.size()));
}

float LunarCycle::restanteEm(float t) const {
    if (duracao <= 0.0f) return 0.0f;
    const float x = std::max(0.0f, t);
    return duracao - std::fmod(x, duracao);
}

const LunarMoon* LunarCycle::find(const std::string& id) const {
    for (const LunarMoon& m : luas) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

namespace {

std::array<uint8_t, 3> readRgb(const Json& j, std::array<uint8_t, 3> padrao) {
    if (!j.is_array() || j.size() != 3) return padrao;
    std::array<uint8_t, 3> c{};
    for (size_t i = 0; i < 3; ++i) c[i] = static_cast<uint8_t>(std::clamp(j[i].get<int>(), 0, 255));
    return c;
}

FaunaTaming readTaming(const Json& j) {
    FaunaTaming d;
    d.ativa = true;
    d.montaria = j.at("montaria").get<std::string>();
    d.isca = j.value("isca", std::string());
    d.iscaQtd = j.value("isca_qtd", d.iscaQtd);
    d.nivelMin = j.value("nivel_min", d.nivelMin);
    d.tempo = j.value("tempo", d.tempo);
    d.alcance = j.value("alcance", d.alcance);
    d.velocidadeMax = j.value("velocidade_max", d.velocidadeMax);
    d.tolerancia = j.value("tolerancia", d.tolerancia);
    d.recuo = j.value("recuo", d.recuo);
    d.fugaComIsca = j.value("fuga_com_isca", d.fugaComIsca);
    d.recarga = j.value("recarga", d.recarga);
    d.fraseInicio = j.value("frase_inicio", std::string());
    d.fraseSucesso = j.value("frase_sucesso", std::string());
    d.fraseFalha = j.value("frase_falha", std::string());
    if (d.tempo <= 0.0f || d.alcance <= 0.0f || d.iscaQtd < 0 || d.nivelMin < 1 || d.tolerancia <= 0.0f) {
        throw std::runtime_error("doma: tempo, alcance, tolerância, nível ou isca inválidos");
    }
    return d;
}

FaunaSpec readSpec(const std::string& id, const Json& j) {
    FaunaSpec s;
    s.id = id;
    const std::string comp = j.value("comportamento", std::string("pacifico"));
    if (!parseFaunaBehavior(comp, s.comportamento)) throw std::runtime_error("comportamento desconhecido: " + comp);
    for (const Json& h : j.at("habitats")) {
        FaunaHabitat hb;
        hb.distrito = h.at("distrito").get<std::string>();
        hb.mundo = h.value("mundo", hb.mundo);
        hb.max = h.value("max", hb.max);
        hb.respawn = h.value("respawn", hb.respawn);
        hb.distanciaMinJogador = h.value("distancia_min_jogador", hb.distanciaMinJogador);
        if (h.contains("bando") && h["bando"].is_array() && h["bando"].size() == 2) {
            hb.bandoMin = h["bando"][0].get<int>();
            hb.bandoMax = h["bando"][1].get<int>();
        }
        if (hb.max < 1 || hb.respawn < 0.0f || hb.bandoMin < 1 || hb.bandoMax < hb.bandoMin) {
            throw std::runtime_error("habitat '" + hb.distrito + "': max, respawn ou bando inválidos");
        }
        s.habitats.push_back(std::move(hb));
    }
    if (s.habitats.empty()) throw std::runtime_error("sem habitats");
    for (const Json& l : j.value("luas", Json::array())) s.luas.push_back(l.get<std::string>());
    s.alerta = j.value("alerta", s.alerta);
    s.fuga = j.value("fuga", s.fuga);
    s.fugaCorrida = j.value("fuga_corrida", s.fugaCorrida);
    s.fugaFim = j.value("fuga_fim", s.fugaFim);
    s.territorio = j.value("territorio", s.territorio);
    s.aviso = j.value("aviso", s.aviso);
    s.perseguir = j.value("perseguir", s.perseguir);
    s.memoria = j.value("memoria", s.memoria);
    s.pastar = j.value("pastar", s.pastar);
    s.pastarMin = j.value("pastar_min", s.pastarMin);
    s.pastarMax = j.value("pastar_max", s.pastarMax);
    s.voa = j.value("voa", s.voa);
    s.alturaVoo = j.value("altura_voo", s.alturaVoo);
    s.multCorrida = j.value("mult_corrida", s.multCorrida);
    if (j.contains("brilho")) s.brilho = readRgb(j["brilho"], s.brilho);
    s.brilhoForca = std::clamp(j.value("brilho_forca", s.brilhoForca), 0.0f, 1.0f);
    s.brilhoRaio = j.value("brilho_raio", s.brilhoRaio);
    if (j.contains("doma")) s.doma = readTaming(j["doma"]);
    s.habito = j.value("habito", std::string());
    s.aviso_aparece = j.value("aviso_aparece", std::string());
    if (s.alerta < 0.0f || s.fuga < 0.0f || s.fugaFim < 1.0f || s.pastarMax < s.pastarMin || s.multCorrida < 1.0f) {
        throw std::runtime_error("alerta, fuga, fuga_fim, pastar ou mult_corrida inválidos");
    }
    if (s.comportamento == FaunaBehavior::Territorial && s.territorio <= 0.0f) {
        throw std::runtime_error("territorial precisa de 'territorio' > 0");
    }
    return s;
}

} // namespace

bool FaunaDatabase::loadFromFile(const std::string& path, MobDatabase& mobs, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, mobs, err);
}

bool FaunaDatabase::loadFromJson(const Json& root, MobDatabase& mobs, std::string* err) {
    FaunaDatabase d;
    std::string atual;
    mobs.clearFauna();
    try {
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            FaunaRules& g = d.regras_;
            g.distanciaMinJogador = r.value("distancia_min_jogador", g.distanciaMinJogador);
            g.tentativasPonto = r.value("tentativas_ponto", g.tentativasPonto);
            g.raioRecolher = r.value("raio_recolher", g.raioRecolher);
            g.graca = r.value("graca", g.graca);
            g.raioAtivo = r.value("raio_ativo", g.raioAtivo);
            g.cura = std::clamp(r.value("cura", g.cura), 0.0f, 1.0f);
        }
        {
            atual = "ciclo_lunar";
            const Json& c = root.at("ciclo_lunar");
            d.ciclo_.duracao = c.value("duracao", d.ciclo_.duracao);
            d.ciclo_.aviso = c.value("aviso", d.ciclo_.aviso);
            for (const Json& l : c.at("luas")) {
                LunarMoon m;
                m.id = l.at("id").get<std::string>();
                atual = "lua " + m.id;
                m.nome = l.value("nome", m.id);
                m.descricao = l.value("descricao", std::string());
                m.indice = l.value("indice", static_cast<int>(d.ciclo_.luas.size()));
                if (l.contains("cor")) m.cor = readRgb(l["cor"], m.cor);
                if (d.ciclo_.find(m.id)) throw std::runtime_error("lua duplicada");
                d.ciclo_.luas.push_back(std::move(m));
            }
            if (d.ciclo_.luas.empty() || d.ciclo_.duracao <= 0.0f) throw std::runtime_error("ciclo sem luas ou duração inválida");
        }
        for (const Json& j : root.at("especies")) {
            atual = j.value("id", std::string("?"));
            MobDef m = parseMobDef(j);
            FaunaSpec s = readSpec(m.id, j.at("fauna"));
            for (const std::string& l : s.luas) {
                if (!d.ciclo_.find(l)) throw std::runtime_error("lua desconhecida: " + l);
            }
            if (m.distrito.empty()) m.distrito = s.habitats.front().distrito;
            // Quem briga é o FaunaSystem: o mob nunca é "agressivo" pelo NpcSystem.
            m.agressivo = s.comportamento == FaunaBehavior::Hostil || s.comportamento == FaunaBehavior::Territorial;
            if (m.percepcao <= 0.0f) m.percepcao = s.alerta;
            std::string e2;
            if (!mobs.addFauna(std::move(m), &e2)) throw std::runtime_error(e2);
            d.especies_.push_back(std::move(s));
        }
    } catch (const std::exception& e) {
        mobs.clearFauna();
        if (err) *err = "fauna.json: " + atual + ": " + e.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

const FaunaSpec* FaunaDatabase::find(const std::string& id) const {
    for (const FaunaSpec& s : especies_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

} // namespace warlock
