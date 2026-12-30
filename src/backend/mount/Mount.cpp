#include "mount/Mount.hpp"

#include <algorithm>

#include "entity/Entity.hpp"
#include "world/World.hpp"

namespace warlock {
namespace {
std::array<uint8_t, 3> rgb(const Json& j, std::array<uint8_t, 3> padrao) {
    if (!j.is_array() || j.size() != 3) return padrao;
    std::array<uint8_t, 3> c{};
    for (size_t i = 0; i < 3; ++i) c[i] = static_cast<uint8_t>(std::clamp(j[i].get<int>(), 0, 255));
    return c;
}
} // namespace

bool MountDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool MountDatabase::loadFromJson(const Json& root, std::string* err) {
    std::vector<MountDef> out;
    try {
        for (const Json& j : root.at("montarias")) {
            MountDef m;
            m.id = j.at("id").get<std::string>();
            m.nome = j.value("nome", m.id);
            m.lore = j.value("lore", "");
            m.modelo = j.value("modelo", "");
            m.nivel = j.value("nivel", m.nivel);
            m.voa = j.value("voa", m.voa);
            m.velocidade = j.value("velocidade", m.velocidade);
            m.multCorrida = j.value("mult_corrida", m.multCorrida);
            m.velocidadeVoo = j.value("velocidade_voo", m.velocidadeVoo);
            m.subida = j.value("subida", m.subida);
            m.altitudeMax = j.value("altitude_max", m.altitudeMax);
            m.aceleracao = j.value("aceleracao", m.aceleracao);
            m.pulo = j.value("pulo", m.pulo);
            m.raio = j.value("raio", m.raio);
            m.comprimento = j.value("comprimento", m.comprimento);
            m.pairar = j.value("pairar", m.pairar);
            m.ritmo = j.value("ritmo", m.ritmo);
            m.asas = j.value("asas", m.asas);
            m.ossoSela = j.value("osso_sela", "");
            if (j.contains("sela") && j["sela"].is_array() && j["sela"].size() == 3) {
                m.sela = Vec3{j["sela"][0].get<float>(), j["sela"][1].get<float>(), j["sela"][2].get<float>()};
            }
            if (j.contains("rotacao") && j["rotacao"].is_array() && j["rotacao"].size() == 3) {
                m.rotacao = Vec3{j["rotacao"][0].get<float>(), j["rotacao"][1].get<float>(), j["rotacao"][2].get<float>()};
            }
            if (j.contains("anim")) {
                const Json& a = j["anim"];
                m.anim.parado = a.value("parado", "");
                m.anim.andar = a.value("andar", "");
                m.anim.correr = a.value("correr", "");
                m.anim.voar = a.value("voar", "");
                m.anim.voarRapido = a.value("voar_rapido", "");
            }
            m.ossoCorpo = j.value("osso_corpo", "");
            for (const Json& gj : j.value("marchas", Json::array())) {
                MountGait g;
                g.clipe = gj.at("clipe").get<std::string>();
                g.natural = gj.value("natural", g.natural);
                g.ate = gj.value("ate", g.ate);
                g.inclinacao = gj.value("inclinacao", g.inclinacao);
                if (g.natural <= 0.0f || (!m.marchas.empty() && g.ate <= m.marchas.back().ate)) {
                    if (err) *err = "montarias.json: marcha inválida em " + m.id + ": " + g.clipe;
                    return false;
                }
                m.marchas.push_back(std::move(g));
            }
            if (j.contains("tinta")) m.tinta = rgb(j["tinta"], m.tinta);
            if (j.contains("brilho")) m.brilho = rgb(j["brilho"], m.brilho);
            for (const Json& pj : j.value("pecas", Json::array())) {
                MountPart pc;
                pc.malha = pj.at("malha").get<std::string>();
                if (pj.contains("cor")) {
                    pc.temCor = true;
                    pc.cor = rgb(pj["cor"], pc.cor);
                }
                pc.emissivo = std::clamp(pj.value("emissivo", 0.0f), 0.0f, 1.0f);
                m.pecas.push_back(std::move(pc));
            }
            if (j.contains("sopro")) {  // [sopro]
                const Json& s = j["sopro"];
                BreathDef& b = m.sopro;
                b.nome = s.at("nome").get<std::string>();
                b.nivel = s.value("nivel", b.nivel);
                b.dano = s.at("dano").get<float>();
                b.tipoDano = s.value("tipo_dano", b.tipoDano);
                b.intervalo = s.value("intervalo", b.intervalo);
                b.preparo = s.value("preparo", b.preparo);
                b.duracao = s.value("duracao", b.duracao);
                b.energia = s.value("energia", b.energia);
                b.recarga = s.value("recarga", b.recarga);
                b.alcance = s.value("alcance", b.alcance);
                b.angulo = s.value("angulo", b.angulo);
                b.velocidade = s.value("velocidade", b.velocidade);
                b.raioImpacto = s.value("raio_impacto", b.raioImpacto);
                b.efeito = s.value("efeito", "");
                b.potencia = s.value("potencia", b.potencia);
                if (s.contains("boca")) b.boca = Vec3{s["boca"].at(0).get<float>(), s["boca"].at(1).get<float>(), s["boca"].at(2).get<float>()};
                if (s.contains("cor")) b.cor = rgb(s["cor"], b.cor);
                if (b.dano <= 0.0f || b.intervalo <= 0.0f || b.duracao <= 0.0f || b.alcance <= 0.0f || b.energia < 0.0f ||
                    b.recarga < b.preparo + b.duracao) {
                    if (err) *err = "montarias.json: sopro inválido em " + m.id;
                    return false;
                }
            }
            m.exigeDoma = j.value("exige_doma", m.exigeDoma);
            for (const Json& r : j.value("racas_proibidas", Json::array())) m.racasProibidas.push_back(r.get<std::string>());
            if (std::any_of(out.begin(), out.end(), [&](const MountDef& o) { return o.id == m.id; })) {
                if (err) *err = "montarias.json: id repetido: " + m.id;
                return false;
            }
            out.push_back(std::move(m));
        }
    } catch (const std::exception& ex) {
        if (err) *err = std::string("montarias.json: ") + ex.what();
        return false;
    }
    mounts_ = std::move(out);
    return true;
}

const MountDef* MountDatabase::find(const std::string& id) const {
    for (const MountDef& m : mounts_) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

bool MountDef::permiteRaca(const std::string& racaId) const {
    return std::find(racasProibidas.begin(), racasProibidas.end(), racaId) == racasProibidas.end();
}

std::vector<const MountDef*> MountDatabase::unlocked(int nivel, const std::string& racaId,
                                                     const std::set<std::string>* domadas) const {
    std::vector<const MountDef*> v;
    for (const MountDef& m : mounts_) {
        if (m.exigeDoma && !(domadas && domadas->count(m.id))) continue;  // [fauna] ainda selvagem
        if (m.nivel <= nivel && (racaId.empty() || m.permiteRaca(racaId))) v.push_back(&m);
    }
    return v;
}

int chooseGait(const MountDef& m, float velocidade, int atual) {
    constexpr float kFolga = 0.08f;
    const int n = static_cast<int>(m.marchas.size());
    for (int i = 0; i < n; ++i) {
        float limite = m.marchas[static_cast<size_t>(i)].ate;
        if (atual >= 0) limite *= i < atual ? 1.0f - kFolga : 1.0f + kFolga;
        if (velocidade <= limite || i == n - 1) return i;
    }
    return -1;
}

float gaitRate(const MountGait& g, float velocidade) {
    return std::clamp(velocidade / g.natural, 0.55f, 1.6f);
}

MountResult mountUp(World& world, Entity& e, const MountDef& m) {
    (void)world;
    if (!e.combate.vivo) return MountResult::Morto;
    if (!e.montaria.id.empty()) return MountResult::JaMontado;
    if (!m.permiteRaca(e.racaId)) return MountResult::RacaIncompativel;
    if (e.progresso.nivel < m.nivel) return MountResult::Bloqueada;
    if (!e.noChao) return MountResult::NoAr;
    e.montaria.id = m.id;
    e.montaria.raioAPe = e.raio;
    e.raio = m.raio;
    e.montaria.voando = false;
    e.vel = Vec3{};
    return MountResult::Ok;
}

MountResult dismount(World& world, Entity& e, bool forcar) {
    if (e.montaria.id.empty()) return MountResult::NaoMontado;
    if (!forcar && e.pos.y - world.supportHeight(e.pos, e.raio, e.pos.y) > 0.6f) return MountResult::NoAr;  // pouse antes
    e.montaria.id.clear();
    e.montaria.voando = false;
    e.raio = e.montaria.raioAPe;
    e.vel.x = e.vel.z = 0.0f;
    return MountResult::Ok;
}

} // namespace warlock
