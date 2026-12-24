#include "ability/Ability.hpp"

#include <algorithm>

namespace warlock {

void AbilityMods::add(const AbilityMods& o) {
    multDano *= o.multDano;
    reducaoDano = 1.0f - (1.0f - reducaoDano) * (1.0f - o.reducaoDano);
    multVelocidade *= o.multVelocidade;
    multXp *= o.multXp;
    regenVida += o.regenVida;
    regenEnergia += o.regenEnergia;
    vidaMax += o.vidaMax;
    energiaMax += o.energiaMax;
    critico += o.critico;
    multHabilidade *= o.multHabilidade;
    multCusto *= o.multCusto;
    multRecarga *= o.multRecarga;
    invulneravel = invulneravel || o.invulneravel;
}

void AbilityMods::add(const AbilityEffect& e) {
    multDano *= e.multDano;
    reducaoDano = 1.0f - (1.0f - reducaoDano) * (1.0f - std::clamp(e.reducaoDano, 0.0f, 0.95f));
    multVelocidade *= e.multVelocidade;
    multXp *= e.multXp;
    regenVida += e.regenVida;
    regenEnergia += e.regenEnergia;
    vidaMax += e.vidaMax;
    energiaMax += e.energiaMax;
    critico += e.critico;
    multHabilidade *= e.multHabilidade;
    multCusto *= e.multCusto;
    multRecarga *= e.multRecarga;
    invulneravel = invulneravel || e.invulneravel;
}

bool AbilityDef::deItem() const { return raca == AbilityDatabase::kRacaItem; }

bool AbilityDef::permite(const std::string& racaId, const std::string& classeId) const {
    if (deItem()) return false;
    if (classe.empty()) return raca == racaId;
    return classe == classeId && (raca.empty() || raca == racaId);
}

bool AbilityDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool AbilityDatabase::loadFromJson(const Json& root, std::string* err) {
    AbilityDatabase d;
    try {
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            d.regras_.teclas = r.value("teclas", d.regras_.teclas);
            d.regras_.escalaPorNivel = r.value("escala_por_nivel", d.regras_.escalaPorNivel);
            d.regras_.marcaPadrao = r.value("marca_padrao", d.regras_.marcaPadrao);
        }
        for (const Json& j : root.at("habilidades")) {
            AbilityDef a;
            a.id = j.at("id").get<std::string>();
            a.raca = j.value("raca", std::string());
            a.classe = j.value("classe", std::string());
            if (a.raca.empty() && a.classe.empty()) {
                if (err) *err = "habilidades.json: '" + a.id + "' sem raca nem classe";
                return false;
            }
            if (a.deItem() && !a.classe.empty()) {
                if (err) *err = "habilidades.json: '" + a.id + "' é de item e não pode ter classe";
                return false;
            }
            a.nome = j.value("nome", a.id);
            a.descricao = j.value("descricao", std::string());
            const std::string tipo = j.value("tipo", std::string("ativa"));
            if (tipo != "ativa" && tipo != "passiva") {
                if (err) *err = "habilidades.json: '" + a.id + "' com tipo inválido: " + tipo;
                return false;
            }
            a.tipo = tipo == "passiva" ? AbilityKind::Passiva : AbilityKind::Ativa;
            a.nivel = std::max(1, j.value("nivel", 1));
            a.custo = std::max(0.0f, j.value("custo", 0.0f));
            a.recarga = std::max(0.0f, j.value("recarga", 0.0f));
            if (j.contains("cor")) {
                for (size_t i = 0; i < 3 && i < j["cor"].size(); ++i) a.cor[i] = j["cor"][i].get<uint8_t>();
            }
            const Json e = j.value("efeito", Json::object());
            AbilityEffect& f = a.efeito;
            f.dano = e.value("dano", f.dano);
            f.tipoDano = e.value("tipo_dano", f.tipoDano);
            f.alcance = e.value("alcance", f.alcance);
            f.angulo = e.value("angulo", f.angulo);
            f.raio = e.value("raio", f.raio);
            f.atordoa = e.value("atordoa", f.atordoa);
            f.impulso = e.value("impulso", f.impulso);
            f.cura = e.value("cura", f.cura);
            f.energia = e.value("energia", f.energia);
            for (const Json& s : e.value("aplica", Json::array())) {
                f.aplica.push_back({s.at("efeito").get<std::string>(), std::max(0.0f, s.value("potencia", 1.0f))});
            }
            f.duracao = e.value("duracao", f.duracao);
            f.invulneravel = e.value("invulneravel", f.invulneravel);
            f.multDano = e.value("mult_dano", f.multDano);
            f.reducaoDano = e.value("reducao_dano", f.reducaoDano);
            f.multVelocidade = e.value("mult_velocidade", f.multVelocidade);
            f.marca = e.value("marca", f.marca);
            f.multXp = e.value("mult_xp", f.multXp);
            f.regenVida = e.value("regen_vida", f.regenVida);
            f.regenEnergia = e.value("regen_energia", f.regenEnergia);
            f.vidaMax = e.value("vida_max", f.vidaMax);
            f.energiaMax = e.value("energia_max", f.energiaMax);
            f.critico = e.value("critico", f.critico);
            f.multHabilidade = e.value("mult_habilidade", f.multHabilidade);
            f.multCusto = e.value("mult_custo", f.multCusto);
            f.multRecarga = e.value("mult_recarga", f.multRecarga);
            if (d.find(a.id)) {
                if (err) *err = "habilidades.json: id repetido: " + a.id;
                return false;
            }
            d.lista_.push_back(std::move(a));
        }
    } catch (const std::exception& ex) {
        if (err) *err = std::string("habilidades.json: ") + ex.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

const AbilityDef* AbilityDatabase::find(const std::string& id) const {
    for (const AbilityDef& a : lista_) {
        if (a.id == id) return &a;
    }
    return nullptr;
}

std::vector<const AbilityDef*> AbilityDatabase::forRace(const std::string& raca) const {
    std::vector<const AbilityDef*> out;
    for (const AbilityDef& a : lista_) {
        if (a.classe.empty() && a.raca == raca) out.push_back(&a);
    }
    return out;
}

std::vector<const AbilityDef*> AbilityDatabase::forClass(const std::string& raca, const std::string& classe) const {
    std::vector<const AbilityDef*> out;
    for (const AbilityDef& a : lista_) {
        if (!a.classe.empty() && a.permite(raca, classe)) out.push_back(&a);
    }
    return out;
}

std::vector<const AbilityDef*> AbilityDatabase::actives(const std::string& raca, const std::string& classe) const {
    std::vector<const AbilityDef*> out;
    for (const AbilityDef& a : lista_) {
        if (a.tipo == AbilityKind::Ativa && a.permite(raca, classe)) out.push_back(&a);
    }
    return out;
}

std::vector<const AbilityDef*> AbilityDatabase::unlockedBetween(const std::string& raca, int nivelAnterior, int nivelNovo,
                                                                const std::string& classe) const {
    std::vector<const AbilityDef*> out;
    for (const AbilityDef& a : lista_) {
        if (!a.classe.empty() && a.tipo == AbilityKind::Passiva) continue;  // essas evoluem na árvore (#149)
        if (a.permite(raca, classe) && a.nivel > nivelAnterior && a.nivel <= nivelNovo) out.push_back(&a);
    }
    return out;
}

std::vector<const AbilityDef*> AbilityDatabase::defaultLoadout(const std::string& raca, const std::string& classe,
                                                               bool classeEscolhida) const {
    std::vector<const AbilityDef*> out = actives(raca, classeEscolhida ? classe : std::string());
    std::stable_sort(out.begin(), out.end(), [&](const AbilityDef* a, const AbilityDef* b) {
        return a->nivel != b->nivel ? a->nivel < b->nivel : !a->classe.empty() && b->classe.empty();
    });
    out.resize(static_cast<size_t>(std::max(0, regras_.teclas)), nullptr);
    return out;
}

std::vector<const AbilityDef*> AbilityDatabase::loadout(const std::string& raca, const std::string& classe,
                                                        bool classeEscolhida,
                                                        const std::vector<std::string>& equipadas) const {
    const std::vector<const AbilityDef*> padrao = defaultLoadout(raca, classe, classeEscolhida);
    if (equipadas.empty()) return padrao;
    std::vector<const AbilityDef*> out(padrao.size(), nullptr);
    const auto usada = [&](const AbilityDef* a) { return std::find(out.begin(), out.end(), a) != out.end(); };
    std::vector<size_t> invalidas;
    for (size_t i = 0; i < out.size() && i < equipadas.size(); ++i) {
        if (equipadas[i].empty()) continue;
        const AbilityDef* a = find(equipadas[i]);
        if (a && a->tipo == AbilityKind::Ativa && a->permite(raca, classe) && !usada(a)) out[i] = a;
        else invalidas.push_back(i);
    }
    for (size_t i : invalidas) {
        for (const AbilityDef* a : padrao) {
            if (!a || usada(a)) continue;
            out[i] = a;
            break;
        }
    }
    return out;
}

AbilityMods AbilityDatabase::passives(const std::string& raca, int nivel) const {
    AbilityMods m;
    for (const AbilityDef& a : lista_) {
        if (a.classe.empty() && a.raca == raca && a.tipo == AbilityKind::Passiva && a.nivel <= nivel) m.add(a.efeito);
    }
    return m;
}

} // namespace warlock
