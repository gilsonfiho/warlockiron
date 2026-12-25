#include "progression/Progression.hpp"

#include <algorithm>
#include <cmath>

#include "ability/SkillTree.hpp"
#include "entity/Entity.hpp"
#include "world/GameData.hpp"

namespace warlock {

namespace {

Json attributesToJson(const Attributes& a) {
    return Json{{"forca", a.forca},       {"agilidade", a.agilidade},   {"intelecto", a.intelecto},
                {"vigor", a.vigor},       {"tecnologia", a.tecnologia}, {"magia", a.magia}};
}

Attributes attributesFromJson(const Json& j) {
    Attributes a{0, 0, 0, 0, 0, 0};
    if (!j.is_object()) return a;
    for (const std::string& n : attributeNames()) *attributeByName(a, n) = std::max(0, j.value(n, 0));
    return a;
}

} // namespace

int64_t ProgressionDef::Linear::valor(int nivel) const {
    return static_cast<int64_t>(std::lround(base + porNivel * static_cast<float>(std::max(1, nivel))));
}

bool ProgressionDef::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool ProgressionDef::loadFromJson(const Json& root, std::string* err) {
    try {
        ProgressionDef d;
        d.nivelMax_ = root.at("nivel_maximo").get<int>();
        if (d.nivelMax_ < 2) {
            if (err) *err = "progressao.json: nivel_maximo precisa ser 2 ou mais";
            return false;
        }
        const Json& c = root.at("curva");
        d.curvaBase_ = c.value("base", d.curvaBase_);
        d.curvaExpoente_ = c.value("expoente", d.curvaExpoente_);
        d.arredondar_ = std::max(1, c.value("arredondar", d.arredondar_));
        if (root.contains("por_nivel")) {
            const Json& p = root["por_nivel"];
            d.vidaPorNivel_ = p.value("vida", 0.0f);
            d.energiaPorNivel_ = p.value("energia", 0.0f);
            d.pontosPorNivel_ = p.value("pontos_atributo", 0);
        }
        if (root.contains("crescimento_racial")) {
            const Json& r = root["crescimento_racial"];
            d.racialACada_ = r.value("a_cada_niveis", 0);
            if (r.contains("ciclos")) {
                for (auto it = r["ciclos"].begin(); it != r["ciclos"].end(); ++it) {
                    std::vector<std::string> ciclo;
                    for (const Json& a : it.value()) {
                        const std::string nome = a.get<std::string>();
                        if (std::find(attributeNames().begin(), attributeNames().end(), nome) == attributeNames().end()) {
                            if (err) *err = "progressao.json: atributo inválido no ciclo de " + it.key() + ": " + nome;
                            return false;
                        }
                        ciclo.push_back(nome);
                    }
                    d.ciclos_[it.key()] = std::move(ciclo);
                }
            }
        }
        const Json& xp = root.at("xp");
        if (xp.contains("abate")) {
            const Json& a = xp["abate"];
            d.abateBase_ = a.value("base", d.abateBase_);
            d.abatePorNivel_ = a.value("por_nivel_mob", d.abatePorNivel_);
            d.bonusAcima_ = a.value("bonus_por_nivel_acima", d.bonusAcima_);
            d.multMax_ = a.value("multiplicador_maximo", d.multMax_);
            d.penalidadeAbaixo_ = a.value("penalidade_por_nivel_abaixo", d.penalidadeAbaixo_);
            d.multMin_ = a.value("multiplicador_minimo", d.multMin_);
            d.semXpAbaixo_ = a.value("sem_xp_abaixo", d.semXpAbaixo_);
        }
        auto linear = [](const Json& j) {
            Linear l;
            l.base = j.value("base", 0.0f);
            l.porNivel = j.value("por_nivel", 0.0f);
            return l;
        };
        if (xp.contains("missao")) {
            d.missaoPrincipal_ = linear(xp["missao"].value("principal", Json::object()));
            d.missaoSecundaria_ = linear(xp["missao"].value("secundaria", Json::object()));
        }
        if (xp.contains("descoberta")) {
            d.descobertaDistrito_ = linear(xp["descoberta"].value("distrito", Json::object()));
            d.descobertaLocal_ = linear(xp["descoberta"].value("local", Json::object()));
        }
        for (const Json& u : root.value("desbloqueios", Json::array())) {
            LevelUnlock l;
            l.nivel = u.at("nivel").get<int>();
            l.tipo = u.value("tipo", "habilidade");
            l.id = u.at("id").get<std::string>();
            l.nome = u.value("nome", l.id);
            d.desbloqueios_.push_back(std::move(l));
        }
        std::sort(d.desbloqueios_.begin(), d.desbloqueios_.end(),
                  [](const LevelUnlock& a, const LevelUnlock& b) { return a.nivel < b.nivel; });
        if (root.contains("viabilidade")) {
            const Json& v = root["viabilidade"];
            d.ritmo_.abatesPorMinuto = v.value("abates_por_minuto", d.ritmo_.abatesPorMinuto);
            d.ritmo_.minutosPorSecundaria = v.value("minutos_por_missao_secundaria", d.ritmo_.minutosPorSecundaria);
            d.ritmo_.minutosPorPrincipal = v.value("minutos_por_missao_principal", d.ritmo_.minutosPorPrincipal);
        }
        *this = std::move(d);
    } catch (const std::exception& e) {
        if (err) *err = std::string("progressao.json inválido: ") + e.what();
        return false;
    }
    return true;
}

int64_t ProgressionDef::xpParaProximo(int nivel) const {
    if (nivel < 1 || nivel >= nivelMax_) return 0;
    const double bruto = static_cast<double>(curvaBase_) * std::pow(static_cast<double>(nivel), static_cast<double>(curvaExpoente_));
    const int64_t passo = arredondar_;
    const int64_t v = static_cast<int64_t>(std::llround(bruto / static_cast<double>(passo))) * passo;
    return std::max<int64_t>(passo, v);
}

int64_t ProgressionDef::xpTotalAte(int nivel) const {
    int64_t total = 0;
    for (int n = 1; n < std::min(nivel, nivelMax_); ++n) total += xpParaProximo(n);
    return total;
}

float ProgressionDef::multiplicadorAbate(int nivelMob, int nivelJogador) const {
    const int d = nivelMob - nivelJogador;
    if (d >= 0) return std::min(multMax_, 1.0f + bonusAcima_ * static_cast<float>(d));
    if (-d >= semXpAbaixo_) return 0.0f;
    return std::max(multMin_, 1.0f - penalidadeAbaixo_ * static_cast<float>(-d));
}

int64_t ProgressionDef::xpAbate(int nivelMob, int nivelJogador) const {
    const float bruto = abateBase_ + abatePorNivel_ * static_cast<float>(std::max(1, nivelMob));
    return static_cast<int64_t>(std::lround(bruto * multiplicadorAbate(nivelMob, nivelJogador)));
}

int64_t ProgressionDef::xpMissao(MissionKind tipo, int nivelJogador) const {
    return (tipo == MissionKind::Principal ? missaoPrincipal_ : missaoSecundaria_).valor(nivelJogador);
}

int64_t ProgressionDef::xpDescoberta(DiscoveryKind tipo, int nivelJogador) const {
    return (tipo == DiscoveryKind::Distrito ? descobertaDistrito_ : descobertaLocal_).valor(nivelJogador);
}

std::string ProgressionDef::atributoRacial(const std::string& racaId, int nivel) const {
    if (racialACada_ <= 0 || nivel < 2 || nivel % racialACada_ != 0) return "";
    const auto it = ciclos_.find(racaId);
    if (it == ciclos_.end() || it->second.empty()) return "";
    const size_t idx = static_cast<size_t>(nivel / racialACada_ - 1) % it->second.size();
    return it->second[idx];
}

std::vector<LevelUnlock> ProgressionDef::desbloqueiosNoNivel(int nivel) const {
    std::vector<LevelUnlock> out;
    for (const LevelUnlock& u : desbloqueios_) {
        if (u.nivel == nivel) out.push_back(u);
    }
    return out;
}

double ProgressionDef::minutosNoNivel(int nivel) const {
    const double xpPorMinuto = static_cast<double>(ritmo_.abatesPorMinuto) * static_cast<double>(xpAbate(nivel, nivel)) +
                               static_cast<double>(xpMissao(MissionKind::Secundaria, nivel)) / std::max(0.1, static_cast<double>(ritmo_.minutosPorSecundaria)) +
                               static_cast<double>(xpMissao(MissionKind::Principal, nivel)) / std::max(0.1, static_cast<double>(ritmo_.minutosPorPrincipal));
    if (xpPorMinuto <= 0.0) return 0.0;
    return static_cast<double>(xpParaProximo(nivel)) / xpPorMinuto;
}

double ProgressionDef::minutosAteMaximo() const {
    double total = 0.0;
    for (int n = 1; n < nivelMax_; ++n) total += minutosNoNivel(n);
    return total;
}

XpGain addXp(Progress& p, int64_t quantidade, const ProgressionDef& def, const std::string& racaId) {
    XpGain g;
    g.nivelAnterior = g.nivelNovo = p.nivel;
    if (quantidade <= 0 || p.nivel >= def.nivelMaximo()) {
        if (p.nivel >= def.nivelMaximo()) p.xp = 0;
        return g;
    }
    p.xp += quantidade;
    g.xpAplicado = quantidade;
    while (p.nivel < def.nivelMaximo() && p.xp >= def.xpParaProximo(p.nivel)) {
        p.xp -= def.xpParaProximo(p.nivel);
        ++p.nivel;
        p.pontosLivres += def.pontosPorNivel();
        g.pontosGanhos += def.pontosPorNivel();
        const std::string attr = def.atributoRacial(racaId, p.nivel);
        if (int* v = attributeByName(p.racial, attr)) ++*v;
        for (LevelUnlock& u : def.desbloqueiosNoNivel(p.nivel)) g.desbloqueios.push_back(std::move(u));
    }
    if (p.nivel >= def.nivelMaximo()) {
        g.xpAplicado -= p.xp;  // excedente no nível máximo não conta
        p.xp = 0;
    }
    g.nivelNovo = p.nivel;
    return g;
}

bool spendAttributePoint(Progress& p, const std::string& atributo) {
    if (p.pontosLivres <= 0) return false;
    int* v = attributeByName(p.gastos, atributo);
    if (!v) return false;
    ++*v;
    --p.pontosLivres;
    return true;
}

ClassTraits classTraits(const ClassRegistry& classes, const std::string& racaId, const std::string& classeId, int nivel) {
    ClassTraits t;
    t.def = classes.findFor(racaId, classeId);
    t.atributos = classes.attributesAt(t.def, nivel);
    return t;
}

ClassTraits classTraits(const ClassRegistry& classes, const Entity& e) {
    return classTraits(classes, e.racaId, e.classeId, e.progresso.nivel);
}

ClassTraits classTraits(const GameData& data, const Entity& e) {
    ClassTraits t = classTraits(data.classes, e);
    const AbilityMods m = SkillTree::mods(data, e);
    t.vida = m.vidaMax;
    t.energia = m.energiaMax;
    return t;
}

Attributes effectiveAttributes(const RaceDef& race, const ClassTraits& classe, const Progress& p) {
    Attributes a = race.atributos;
    for (const std::string& n : attributeNames()) {
        int& v = *attributeByName(a, n);
        v = std::max(0, v + attributeValue(classe.atributos, n) + attributeValue(p.racial, n) + attributeValue(p.gastos, n));
    }
    return a;
}

DerivedStats computeStats(const RaceDef& race, const ClassTraits& classe, const Progress& p, const ProgressionDef& def) {
    RaceDef r = race;
    r.atributos = effectiveAttributes(race, classe, p);
    DerivedStats s = computeStats(r);
    const float niveis = static_cast<float>(std::max(0, p.nivel - 1));
    s.vidaMax += def.vidaPorNivel() * niveis;
    s.energiaMax += def.energiaPorNivel() * niveis;
    s.vidaMax += classe.vida;
    s.energiaMax += classe.energia;
    if (classe.def) {
        s.vidaMax = std::max(1.0f, s.vidaMax + classe.def->vida);
        s.energiaMax = std::max(0.0f, s.energiaMax + classe.def->energia);
        s.velocidade *= classe.def->velocidade;
    }
    return s;
}

void applyProgressionStats(Entity& e, const RaceDef& race, const ClassTraits& classe, const ProgressionDef& def, bool restaurar) {
    const DerivedStats s = computeStats(race, classe, e.progresso, def);
    const float fv = e.stats.vidaMax > 0.0f ? e.stats.vida / e.stats.vidaMax : 1.0f;
    const float fe = e.stats.energiaMax > 0.0f ? e.stats.energia / e.stats.energiaMax : 1.0f;
    e.stats.vidaMax = s.vidaMax;
    e.stats.energiaMax = s.energiaMax;
    e.stats.vida = restaurar ? s.vidaMax : std::clamp(fv, 0.0f, 1.0f) * s.vidaMax;
    e.stats.energia = restaurar ? s.energiaMax : std::clamp(fe, 0.0f, 1.0f) * s.energiaMax;
    e.velocidade = s.velocidade;
    e.forcaPulo = s.forcaPulo;
}

Json progressToJson(const Progress& p) {
    Json j{{"nivel", p.nivel},
           {"xp", p.xp},
           {"pontos_livres", p.pontosLivres},
           {"gastos", attributesToJson(p.gastos)},
           {"racial", attributesToJson(p.racial)}};
    if (!p.habilidadesEquipadas.empty()) j["habilidades"]["equipadas"] = p.habilidadesEquipadas;
    if (!p.grausHabilidades.empty()) j["habilidades"]["graus"] = p.grausHabilidades;
    return j;
}

Progress progressFromJson(const Json& j) {
    Progress p;
    if (!j.is_object()) return p;
    p.nivel = std::max(1, j.value("nivel", 1));
    p.xp = std::max<int64_t>(0, j.value("xp", static_cast<int64_t>(0)));
    p.pontosLivres = std::max(0, j.value("pontos_livres", 0));
    p.gastos = attributesFromJson(j.value("gastos", Json::object()));
    p.racial = attributesFromJson(j.value("racial", Json::object()));
    // [habilidades] sem a lista (saves anteriores à #148) valem as teclas padrão
    const Json h = j.value("habilidades", Json::object());
    if (h.is_object() && h.contains("equipadas") && h["equipadas"].is_array()) {
        for (const Json& id : h["equipadas"]) p.habilidadesEquipadas.push_back(id.is_string() ? id.get<std::string>() : std::string());
    }
    if (h.is_object() && h.contains("graus") && h["graus"].is_object()) {  // [arvore]
        for (auto it = h["graus"].begin(); it != h["graus"].end(); ++it) {
            if (it->is_number_integer() && it->get<int>() > 0) p.grausHabilidades[it.key()] = it->get<int>();
        }
    }
    return p;
}

} // namespace warlock
