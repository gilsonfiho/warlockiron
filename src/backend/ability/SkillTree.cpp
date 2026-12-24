#include "ability/SkillTree.hpp"

#include <algorithm>
#include <cmath>

#include "charclass/CharacterClass.hpp"
#include "entity/Entity.hpp"
#include "world/GameData.hpp"

namespace warlock {

namespace {
const SkillTreeDef* treeOf(const GameData& data, const Entity& e) {
    return e.kind == EntityKind::Player ? data.arvores.find(e.classeId) : nullptr;
}

// Nível e requisitos atendidos por `g`?
SkillUpgrade liberado(const GameData& data, const SkillTreeDef& t, const AbilityDef& a, const SkillNode& n, int nivel,
                      const SkillGrades& g) {
    if (nivel < a.nivel) return SkillUpgrade::Nivel;
    for (const std::string& r : n.requer) {
        const SkillNode* antes = t.find(r);
        const auto it = g.find(r);
        if (!antes || it == g.end() || it->second < data.arvores.grausExigidos(*antes)) return SkillUpgrade::Requisito;
    }
    return SkillUpgrade::Ok;
}

int soma(const SkillGrades& g) {
    int total = 0;
    for (const auto& [id, n] : g) total += n;
    return total;
}
} // namespace

const SkillNode* SkillTreeDef::find(const std::string& habilidade) const {
    for (const SkillNode& n : nos) {
        if (n.habilidade == habilidade) return &n;
    }
    return nullptr;
}

bool SkillTreeDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool SkillTreeDatabase::loadFromJson(const Json& root, std::string* err) {
    SkillTreeDatabase d;
    try {
        const Json regras = root.value("regras", Json::object());
        d.regras_.pontosPorNivel = std::max(0, regras.value("pontos_por_nivel", d.regras_.pontosPorNivel));
        d.regras_.grausParaAvancar = std::max(1, regras.value("graus_para_avancar", d.regras_.grausParaAvancar));
        for (const Json& j : root.at("arvores")) {
            SkillTreeDef t;
            t.classe = j.at("classe").get<std::string>();
            if (d.find(t.classe)) {
                if (err) *err = "arvores.json: classe repetida: " + t.classe;
                return false;
            }
            t.ramos = j.value("ramos", std::vector<std::string>());
            for (const Json& n : j.at("nos")) {
                SkillNode no;
                no.habilidade = n.at("habilidade").get<std::string>();
                no.ramo = n.value("ramo", 0);
                no.graus = std::max(1, n.value("graus", 1));
                no.requer = n.value("requer", std::vector<std::string>());
                if (t.find(no.habilidade)) {
                    if (err) *err = "arvores.json: '" + no.habilidade + "' repetida em " + t.classe;
                    return false;
                }
                t.nos.push_back(std::move(no));
            }
            d.arvores_.push_back(std::move(t));
        }
    } catch (const std::exception& ex) {
        if (err) *err = std::string("arvores.json: ") + ex.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

bool SkillTreeDatabase::validate(const ClassRegistry& classes, const AbilityDatabase& habilidades,
                                 std::vector<std::string>* errors) const {
    bool ok = true;
    const auto falha = [&](const std::string& msg) {
        ok = false;
        if (errors) errors->push_back("arvores.json: " + msg);
    };
    for (const ClassDef& c : classes.all()) {
        if (!find(c.id)) falha("classe sem árvore: " + c.id);
    }
    for (const SkillTreeDef& t : arvores_) {
        if (!classes.find(t.classe)) falha("árvore de classe inexistente: " + t.classe);
        for (size_t i = 0; i < t.nos.size(); ++i) {
            const SkillNode& n = t.nos[i];
            const AbilityDef* a = habilidades.find(n.habilidade);
            if (!a || a->classe != t.classe) {
                falha("'" + n.habilidade + "' não é uma habilidade de " + t.classe);
                continue;
            }
            if (a->tipo == AbilityKind::Ativa) {
                if (n.graus != 1 || !n.requer.empty()) falha("'" + n.habilidade + "' é ativa: não tem graus nem requisitos");
                continue;
            }
            if (n.ramo < 0 || n.ramo >= static_cast<int>(t.ramos.size())) falha("'" + n.habilidade + "' num ramo que não existe");
            for (const std::string& r : n.requer) {
                const SkillNode* antes = t.find(r);
                const AbilityDef* ra = habilidades.find(r);
                if (!antes || antes >= &n) falha("'" + n.habilidade + "' requer '" + r + "', que não vem antes dela");
                else if (!ra || ra->tipo != AbilityKind::Passiva) falha("'" + n.habilidade + "' requer '" + r + "', que não é passiva");
            }
        }
    }
    for (const AbilityDef& a : habilidades.all()) {
        const SkillTreeDef* t = a.classe.empty() ? nullptr : find(a.classe);
        if (t && !t->find(a.id)) falha("'" + a.id + "' ficou fora da árvore de " + a.classe);
    }
    return ok;
}

const SkillTreeDef* SkillTreeDatabase::find(const std::string& classe) const {
    for (const SkillTreeDef& t : arvores_) {
        if (t.classe == classe) return &t;
    }
    return nullptr;
}

int SkillTreeDatabase::pontosGanhos(int nivel) const { return std::max(0, nivel - 1) * regras_.pontosPorNivel; }

int SkillTreeDatabase::grausExigidos(const SkillNode& requisito) const {
    return std::min(regras_.grausParaAvancar, requisito.graus);
}

SkillGrades SkillTree::grades(const GameData& data, const Entity& e) {
    SkillGrades out;
    const SkillTreeDef* t = treeOf(data, e);
    if (!t || e.progresso.grausHabilidades.empty()) return out;
    int pontos = data.arvores.pontosGanhos(e.progresso.nivel);
    for (const SkillNode& n : t->nos) {
        const auto it = e.progresso.grausHabilidades.find(n.habilidade);
        if (it == e.progresso.grausHabilidades.end()) continue;
        const AbilityDef* a = data.habilidades.find(n.habilidade);
        if (!a || a->tipo != AbilityKind::Passiva || !a->permite(e.racaId, e.classeId)) continue;
        const int g = std::min({it->second, n.graus, pontos});
        if (g <= 0 || liberado(data, *t, *a, n, e.progresso.nivel, out) != SkillUpgrade::Ok) continue;
        out[n.habilidade] = g;
        pontos -= g;
    }
    return out;
}

int SkillTree::grade(const GameData& data, const Entity& e, const std::string& habilidade) {
    const SkillGrades g = grades(data, e);
    const auto it = g.find(habilidade);
    return it == g.end() ? 0 : it->second;
}

int SkillTree::freePoints(const GameData& data, const Entity& e) {
    if (!treeOf(data, e)) return 0;
    return data.arvores.pontosGanhos(e.progresso.nivel) - soma(grades(data, e));
}

SkillUpgrade SkillTree::check(const GameData& data, const Entity& e, const std::string& habilidade) {
    const SkillTreeDef* t = treeOf(data, e);
    const SkillNode* n = t ? t->find(habilidade) : nullptr;
    const AbilityDef* a = data.habilidades.find(habilidade);
    if (!n || !a || a->tipo != AbilityKind::Passiva || !a->permite(e.racaId, e.classeId)) return SkillUpgrade::Inexistente;
    const SkillGrades g = grades(data, e);
    const auto it = g.find(habilidade);
    if (it != g.end() && it->second >= n->graus) return SkillUpgrade::Maximo;
    const SkillUpgrade r = liberado(data, *t, *a, *n, e.progresso.nivel, g);
    if (r != SkillUpgrade::Ok) return r;
    return data.arvores.pontosGanhos(e.progresso.nivel) > soma(g) ? SkillUpgrade::Ok : SkillUpgrade::SemPontos;
}

SkillUpgrade SkillTree::upgrade(const GameData& data, Entity& e, const std::string& habilidade) {
    const SkillUpgrade r = check(data, e, habilidade);
    if (r != SkillUpgrade::Ok) return r;
    SkillGrades g = grades(data, e);
    ++g[habilidade];
    e.progresso.grausHabilidades = std::move(g);
    return r;
}

bool SkillTree::reset(const GameData& data, Entity& e) {
    const bool tinha = !grades(data, e).empty();
    e.progresso.grausHabilidades.clear();
    return tinha;
}

AbilityMods SkillTree::mods(const GameData& data, const Entity& e) {
    AbilityMods m;
    for (const auto& [id, g] : grades(data, e)) {
        if (const AbilityDef* a = data.habilidades.find(id)) m.add(effectAtGrade(a->efeito, g));
    }
    return m;
}

AbilityEffect effectAtGrade(const AbilityEffect& e, int grau) {
    AbilityEffect f = e;
    const float n = static_cast<float>(std::max(0, grau));
    for (float AbilityEffect::*mult : {&AbilityEffect::multDano, &AbilityEffect::multVelocidade, &AbilityEffect::multXp,
                                       &AbilityEffect::multHabilidade, &AbilityEffect::multCusto, &AbilityEffect::multRecarga}) {
        f.*mult = std::pow(e.*mult, n);
    }
    for (float AbilityEffect::*valor : {&AbilityEffect::regenVida, &AbilityEffect::regenEnergia, &AbilityEffect::vidaMax,
                                        &AbilityEffect::energiaMax, &AbilityEffect::critico}) {
        f.*valor = e.*valor * n;
    }
    f.reducaoDano = 1.0f - std::pow(1.0f - std::clamp(e.reducaoDano, 0.0f, 0.95f), n);
    return f;
}

} // namespace warlock
