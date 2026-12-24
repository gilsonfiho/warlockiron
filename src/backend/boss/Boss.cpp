#include "boss/Boss.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace warlock {

namespace {

Vec3 ponto(const Json& j) {
    return Vec3{j.at(0).get<float>(), 0.0f, j.at(1).get<float>()};
}

BossAttack leAtaque(const Json& j) {
    BossAttack a;
    const std::string tipo = j.at("tipo").get<std::string>();
    if (tipo == "pulso") a.tipo = BossAttackType::Pulso;
    else if (tipo == "marca") a.tipo = BossAttackType::Marca;
    else if (tipo == "anel") a.tipo = BossAttackType::Anel;
    else throw std::runtime_error("ataque desconhecido: " + tipo);
    a.nome = j.value("nome", tipo);
    a.raio = j.at("raio").get<float>();
    a.raioInterno = j.value("raio_interno", 0.0f);
    a.preparo = j.value("preparo", a.preparo);
    a.dano = j.at("dano").get<float>();
    if (a.raio <= 0.0f || a.preparo <= 0.0f || a.raioInterno >= a.raio) throw std::runtime_error("ataque inválido: " + a.nome);
    return a;
}

BossDef leChefe(const Json& j) {
    BossDef d;
    d.id = j.at("id").get<std::string>();
    d.mob = j.at("mob").get<std::string>();
    d.nome = j.at("nome").get<std::string>();
    const Json& arena = j.at("arena");
    d.centro = ponto(arena.at("centro"));
    d.raio = arena.at("raio").get<float>();
    d.entrada = ponto(arena.at("entrada"));
    d.nascimento = ponto(arena.at("nascimento"));
    d.npc = j.value("npc", "");
    d.descer = j.at("flag_descer").get<std::string>();
    d.despertar = j.at("flag_despertar").get<std::string>();
    d.vitoria = j.at("flag_vitoria").get<std::string>();
    d.tituloVitoria = j.value("titulo_vitoria", "");
    d.textoVitoria = j.value("texto_vitoria", "");
    d.rotulo = arena.value("rotulo", "");
    d.titulo = arena.value("titulo", "");
    d.texto = arena.value("texto", "");
    for (const Json& f : j.at("fases")) {
        BossPhase p;
        p.vidaAte = f.value("vida_ate", 1.0f);
        p.nome = f.at("nome").get<std::string>();
        p.aviso = f.value("aviso", "");
        p.intervalo = f.value("intervalo", p.intervalo);
        p.dano = f.value("dano", p.dano);
        p.velocidade = f.value("velocidade", p.velocidade);
        for (const Json& a : f.at("ataques")) p.ataques.push_back(leAtaque(a));
        if (f.contains("reforco")) {
            p.reforco.mob = f["reforco"].value("mob", "");
            p.reforco.quantidade = f["reforco"].value("quantidade", 0);
        }
        if (p.ataques.empty() || p.intervalo <= 0.0f) throw std::runtime_error("fase sem ataque: " + p.nome);
        if (d.fases.empty() ? p.vidaAte < 1.0f : p.vidaAte >= d.fases.back().vidaAte || p.vidaAte <= 0.0f) {
            throw std::runtime_error("vida_ate precisa começar em 1 e decrescer: " + p.nome);
        }
        d.fases.push_back(std::move(p));
    }
    if (d.fases.size() < 2) throw std::runtime_error(d.id + ": um chefe precisa de pelo menos 2 fases");
    for (const Json& v : j.value("variantes", Json::array())) {
        BossVariant x;
        x.flag = v.at("flag").get<std::string>();
        x.reforco = v.value("reforco", "");
        x.reforcoDano = v.value("reforco_dano", x.reforcoDano);
        if (x.reforcoDano <= 0.0f) throw std::runtime_error("reforco_dano precisa ser maior que zero");
        x.entrada = v.value("entrada", "");
        const Json& a = v.at("ajuda");
        const std::string tipo = a.at("tipo").get<std::string>();
        if (tipo == "silencio") x.ajuda = BossAidType::Silencio;
        else if (tipo == "cura") x.ajuda = BossAidType::Cura;
        else throw std::runtime_error("ajuda desconhecida: " + tipo);
        x.intervalo = a.at("intervalo").get<float>();
        x.valor = a.at("valor").get<float>();
        x.aviso = a.value("aviso", "");
        if (x.intervalo <= 0.0f) throw std::runtime_error("intervalo de ajuda inválido");
        d.variantes.push_back(std::move(x));
    }
    return d;
}

} // namespace

const BossVariant* BossDef::variant(const std::set<std::string>& flags) const {
    for (const BossVariant& v : variantes) {
        if (flags.count(v.flag)) return &v;
    }
    return nullptr;
}

bool BossDatabase::loadFromFile(const std::string& path, std::string* err) {
    chefes_.clear();
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "não foi possível abrir " + path;
        return false;
    }
    try {
        return loadFromJson(Json::parse(in, nullptr, true, true), err);
    } catch (const std::exception& e) {
        if (err) *err = path + ": " + e.what();
        return false;
    }
}

bool BossDatabase::loadFromJson(const Json& root, std::string* err) {
    chefes_.clear();
    try {
        for (const Json& j : root.at("chefes")) chefes_.push_back(leChefe(j));
    } catch (const std::exception& e) {
        chefes_.clear();
        if (err) *err = std::string("chefes.json: ") + e.what();
        return false;
    }
    return true;
}

const BossDef* BossDatabase::find(const std::string& id) const {
    for (const BossDef& d : chefes_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

bool BossStrike::hits(const Vec3& p, float raioCorpo) const {
    const float d = distanceXZ(p, centro);
    if (ataque.tipo == BossAttackType::Anel && d + raioCorpo < ataque.raioInterno) return false;
    return d - raioCorpo <= ataque.raio;
}

void BossFight::start(const BossDef& def, const std::set<std::string>& flags) {
    stop();
    def_ = &def;
    variante_ = def.variant(flags);
    ajuda_ = variante_ ? variante_->intervalo : 0.0f;
}

void BossFight::stop() {
    def_ = nullptr;
    variante_ = nullptr;
    fase_ = -1;
    ataque_ = 0;
    espera_ = 0.0f;
    temGolpe_ = false;
}

const BossPhase* BossFight::phase() const {
    return def_ && fase_ >= 0 ? &def_->fases[static_cast<size_t>(fase_)] : nullptr;
}

std::string BossFight::reinforcementMob() const {
    const BossPhase* p = phase();
    if (!p || p->reforco.quantidade <= 0) return {};
    if (!p->reforco.mob.empty()) return p->reforco.mob;
    return variante_ ? variante_->reforco : std::string();
}

MobDef BossFight::reinforcement(const MobDef& mob) const {
    MobDef m = mob;
    m.implacavel = true;
    m.percepcao = 60.0f;
    if (variante_) m.dano *= variante_->reforcoDano;
    return m;
}

std::vector<BossEvent> BossFight::update(float dt, float vida, const Vec3& chefe, const Vec3& jogador) {
    std::vector<BossEvent> out;
    if (!def_ || vida <= 0.0f) {
        temGolpe_ = false;
        return out;
    }
    int alvo = std::max(fase_, 0);
    while (alvo + 1 < static_cast<int>(def_->fases.size()) && vida <= def_->fases[static_cast<size_t>(alvo + 1)].vidaAte) ++alvo;
    if (alvo != fase_) {
        // Cada fase atravessada avisa, mesmo num golpe que pule uma inteira (o reforço dela chega).
        while (fase_ < alvo) {
            ++fase_;
            out.push_back({BossEvent::Tipo::Fase, fase_, {}});
        }
        ataque_ = 0;
        temGolpe_ = false;
        espera_ = phase()->intervalo;
    }
    const BossPhase& p = *phase();
    if (temGolpe_) {
        golpe_.restante -= dt;
        if (golpe_.restante <= 0.0f) {
            out.push_back({BossEvent::Tipo::Golpe, fase_, golpe_});
            temGolpe_ = false;
            espera_ = p.intervalo;
        }
    } else {
        espera_ -= dt;
        if (espera_ <= 0.0f) {
            const BossAttack& a = p.ataques[ataque_++ % p.ataques.size()];
            golpe_ = {a, a.tipo == BossAttackType::Marca ? jogador : chefe, a.preparo};
            temGolpe_ = true;
            out.push_back({BossEvent::Tipo::Preparo, fase_, golpe_});
        }
    }
    if (variante_) {
        ajuda_ -= dt;
        if (ajuda_ <= 0.0f) {
            ajuda_ = variante_->intervalo;
            out.push_back({BossEvent::Tipo::Ajuda, fase_, {}});
        }
    }
    return out;
}

} // namespace warlock
