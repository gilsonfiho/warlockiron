#include "mob/Mob.hpp"

#include <algorithm>
#include <stdexcept>

namespace warlock {

const char* mobTypeName(MobType t) {
    switch (t) {
    case MobType::CriaturaMagica: return "criatura_magica";
    case MobType::Drone: return "drone";
    case MobType::Robo: return "robo";
    case MobType::Mutante: return "mutante";
    case MobType::Fera: return "fera";
    case MobType::Humanoide: return "humanoide";
    }
    return "criatura_magica";
}

bool parseMobType(const std::string& s, MobType& out) {
    if (s == "criatura_magica") { out = MobType::CriaturaMagica; return true; }
    if (s == "drone") { out = MobType::Drone; return true; }
    if (s == "robo") { out = MobType::Robo; return true; }
    if (s == "mutante") { out = MobType::Mutante; return true; }
    if (s == "fera") { out = MobType::Fera; return true; }
    if (s == "humanoide") { out = MobType::Humanoide; return true; }
    return false;
}

const char* mobOriginName(MobOrigin o) {
    switch (o) {
    case MobOrigin::Arcano: return "arcano";
    case MobOrigin::Tecnologico: return "tecnologico";
    case MobOrigin::Hibrido: return "hibrido";
    }
    return "hibrido";
}

bool parseMobOrigin(const std::string& s, MobOrigin& out) {
    if (s == "arcano") { out = MobOrigin::Arcano; return true; }
    if (s == "tecnologico") { out = MobOrigin::Tecnologico; return true; }
    if (s == "hibrido") { out = MobOrigin::Hibrido; return true; }
    return false;
}

namespace {

RaceAnimNames readAnim(const Json& a) {
    RaceAnimNames n;
    n.parado = a.value("parado", std::string());
    n.andar = a.value("andar", n.parado);
    n.correr = a.value("correr", n.andar);
    n.pular = a.value("pular", n.parado);
    n.pularInicio = a.value("pular_inicio", std::string());
    n.atacar = a.value("atacar", std::string());
    n.dano = a.value("dano", std::string());
    n.morrer = a.value("morrer", std::string());
    n.pastar = a.value("pastar", std::string());  // [fauna]
    return n;
}

} // namespace

MobDef parseMobDef(const Json& j) {
    MobDef m;
    m.id = j.at("id").get<std::string>();
    m.nome = j.value("nome", m.id);
    m.descricao = j.value("descricao", std::string());
    const std::string tipo = j.value("tipo", std::string("criatura_magica"));
    if (!parseMobType(tipo, m.tipo)) throw std::runtime_error("tipo desconhecido: " + tipo);
    const std::string origem = j.value("origem", std::string(mobOriginName(m.origem)));
    if (!parseMobOrigin(origem, m.origem)) throw std::runtime_error("origem desconhecida: " + origem);
    m.distrito = j.value("distrito", std::string());
    m.nivel = j.value("nivel", m.nivel);
    m.raca = j.at("raca").get<std::string>();
    m.modelo = j.value("modelo", std::string());
    if (j.contains("anim")) {
        m.anim = readAnim(j["anim"]);
        m.temAnim = true;
    }
    m.escala = j.value("escala", m.escala);
    if (j.contains("tinta")) {
        const Json& t = j["tinta"];
        for (size_t i = 0; i < 3; ++i) m.tinta[i] = static_cast<uint8_t>(std::clamp(t.at(i).get<int>(), 0, 255));
        m.temTinta = true;
    }
    m.vida = j.value("vida", m.vida);
    m.energia = j.value("energia", m.energia);
    m.dano = j.value("dano", m.dano);
    m.arma = j.value("arma", std::string());
    m.velocidade = j.value("velocidade", m.velocidade);
    m.defesa = std::max(0.0f, j.value("defesa", m.defesa));
    m.voo = std::max(0.0f, j.value("voo", m.voo));
    const std::string comp = j.value("comportamento", std::string("vagando"));
    if (!parseBehavior(comp, m.comportamento)) throw std::runtime_error("comportamento desconhecido: " + comp);
    m.raioVagar = j.value("raio_vagar", m.raioVagar);
    if (j.contains("patrulha")) {
        for (const Json& p : j["patrulha"]) m.patrulha.push_back(readVec3(p));
    }
    m.ritmo = j.value("ritmo", m.ritmo);
    m.agressivo = j.value("agressivo", m.agressivo);
    m.percepcao = j.value("percepcao", m.percepcao);
    m.xp = j.value("xp", m.xp);
    m.drops = j.value("drops", std::string());
    if (m.nivel < 1 || m.vida <= 0.0f || m.escala <= 0.0f || m.xp < 0) {
        throw std::runtime_error("nível, vida, escala ou xp inválidos");
    }
    return m;
}

namespace {
MobDef readMob(const Json& j) { return parseMobDef(j); }
} // namespace

bool MobDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool MobDatabase::loadFromJson(const Json& root, std::string* err) {
    MobDatabase d;
    std::string atual;
    try {
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            MobRules& g = d.regras_;
            g.escalaVidaNivel = r.value("escala_vida_nivel", g.escalaVidaNivel);
            g.escalaDanoNivel = r.value("escala_dano_nivel", g.escalaDanoNivel);
            g.tempoCorpo = r.value("tempo_corpo", g.tempoCorpo);
            g.distanciaMinJogador = r.value("distancia_min_jogador", g.distanciaMinJogador);
            g.tentativasPonto = r.value("tentativas_ponto", g.tentativasPonto);
            g.faccao = r.value("faccao", g.faccao);
        }
        for (const Json& j : root.at("mobs")) {
            atual = j.value("id", std::string("?"));
            MobDef m = readMob(j);
            if (d.find(m.id)) throw std::runtime_error("id duplicado");
            d.mobs_.push_back(std::move(m));
        }
        if (root.contains("areas")) {
            for (const Json& j : root["areas"]) {
                MobArea a;
                a.id = j.at("id").get<std::string>();
                atual = "área " + a.id;
                a.distrito = j.at("distrito").get<std::string>();
                a.mundo = j.value("mundo", a.mundo);  // [eldoria]
                a.max = j.value("max", a.max);
                a.respawn = j.value("respawn", a.respawn);
                a.distanciaMinJogador = j.value("distancia_min_jogador", a.distanciaMinJogador);
                for (const Json& e : j.at("mobs")) {
                    MobAreaEntry en;
                    en.mob = e.at("id").get<std::string>();
                    en.peso = e.value("peso", en.peso);
                    if (!d.find(en.mob)) throw std::runtime_error("mob desconhecido: " + en.mob);
                    if (en.peso <= 0.0f) throw std::runtime_error("peso inválido: " + en.mob);
                    a.mobs.push_back(std::move(en));
                }
                if (a.mobs.empty() || a.max < 1 || a.respawn < 0.0f) {
                    throw std::runtime_error("área sem mobs, max ou respawn inválidos");
                }
                d.areas_.push_back(std::move(a));
            }
        }
    } catch (const std::exception& e) {
        if (err) *err = "mobs.json: " + atual + ": " + e.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

const MobDef* MobDatabase::find(const std::string& id) const {
    for (const auto& m : mobs_) {
        if (m.id == id) return &m;
    }
    for (const auto& m : fauna_) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

bool MobDatabase::addFauna(MobDef def, std::string* err) {
    if (find(def.id)) {
        if (err) *err = "fauna.json: id duplicado (já existe em mobs.json ou na fauna): " + def.id;
        return false;
    }
    def.fauna = true;
    fauna_.push_back(std::move(def));
    return true;
}

float MobDatabase::vidaNoNivel(const MobDef& m) const {
    return m.vida * (1.0f + regras_.escalaVidaNivel * static_cast<float>(m.nivel - 1));
}

float MobDatabase::danoNoNivel(const MobDef& m) const {
    return m.dano * (1.0f + regras_.escalaDanoNivel * static_cast<float>(m.nivel - 1));
}

NpcDef MobDatabase::toNpcDef(const MobDef& m) const {
    NpcDef n;
    n.id = m.id;
    n.nome = m.nome;
    n.raca = m.raca;
    n.modelo = m.modelo;
    n.faccao = regras_.faccao;
    n.distrito = m.distrito;
    n.descricao = m.descricao;
    n.aura = "nenhuma";
    n.comportamento = m.comportamento;
    n.raioVagar = m.raioVagar;
    n.patrulha = m.patrulha;
    n.ritmo = m.ritmo;
    n.esperaMin = 1.5f;
    n.esperaMax = 4.5f;
    n.olharJogador = false;
    n.mob = true;
    n.externo = m.fauna;  // [fauna] quem pensa é o FaunaSystem
    n.agressivo = m.agressivo;
    n.raioAgressao = m.percepcao;
    return n;
}

// ---------------------------------------------------------------------------

bool DropDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool DropDatabase::loadFromJson(const Json& root, std::string* err) {
    DropDatabase d;
    try {
        for (const Json& j : root.at("tabelas")) {
            DropTable t;
            t.id = j.at("id").get<std::string>();
            for (const Json& i : j.at("itens")) {
                DropEntry e;
                e.item = i.at("item").get<std::string>();
                e.chance = i.value("chance", e.chance);
                e.min = i.value("min", e.min);
                e.max = i.value("max", std::max(e.min, e.max));
                if (e.chance < 0.0f || e.chance > 1.0f || e.min < 1 || e.max < e.min) {
                    throw std::runtime_error("tabela '" + t.id + "': item '" + e.item + "' com chance ou quantidade inválida");
                }
                t.itens.push_back(std::move(e));
            }
            if (d.find(t.id)) throw std::runtime_error("tabela duplicada: " + t.id);
            d.tabelas_.push_back(std::move(t));
        }
    } catch (const std::exception& e) {
        if (err) *err = std::string("drops.json inválido: ") + e.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

bool DropDatabase::appendFromJson(const Json& root, std::string* err) {
    if (!root.contains("tabelas")) return true;
    DropDatabase extra;
    if (!extra.loadFromJson(root, err)) return false;
    for (const DropTable& t : extra.tabelas_) {
        if (find(t.id)) {
            if (err) *err = "drops extras: tabela duplicada: " + t.id;
            return false;
        }
    }
    for (DropTable& t : extra.tabelas_) tabelas_.push_back(std::move(t));
    return true;
}

const DropTable* DropDatabase::find(const std::string& id) const {
    for (const auto& t : tabelas_) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

std::vector<DropRoll> DropDatabase::roll(const std::string& tabela, Random& rng) const {
    std::vector<DropRoll> out;
    const DropTable* t = find(tabela);
    if (!t) return out;
    for (const DropEntry& e : t->itens) {
        if (!rng.chance(e.chance)) continue;
        out.push_back({e.item, rng.rangeInt(e.min, e.max)});
    }
    return out;
}

} // namespace warlock
