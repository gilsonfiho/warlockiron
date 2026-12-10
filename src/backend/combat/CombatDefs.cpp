#include "combat/CombatDefs.hpp"

#include <algorithm>

namespace warlock {

bool CombatDefs::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool CombatDefs::loadFromJson(const Json& root, std::string* err) {
    try {
        CombatDefs d;
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            CombatRules& g = d.regras;
            g.tempoRenascer = r.value("tempo_renascer", g.tempoRenascer);
            g.tempoRenascerNpc = r.value("tempo_renascer_npc", g.tempoRenascerNpc);
            g.vidaAoRenascer = r.value("vida_ao_renascer", g.vidaAoRenascer);
            g.danoMinimo = r.value("dano_minimo", g.danoMinimo);
            g.bonusForca = r.value("bonus_forca", g.bonusForca);
            g.resistenciaMax = r.value("resistencia_max", g.resistenciaMax);
            g.fraquezaMax = r.value("fraqueza_max", g.fraquezaMax);
            g.esperaRegen = r.value("espera_regen", g.esperaRegen);
            g.regenVida = r.value("regen_vida", g.regenVida);
            g.movimentoNoGolpe = r.value("movimento_no_golpe", g.movimentoNoGolpe);
            g.atacarNeutros = r.value("atacar_neutros", g.atacarNeutros);
        }
        if (root.contains("ia_hostil")) {
            const Json& i = root["ia_hostil"];
            HostileAiDefs& h = d.ia;
            h.raioAgressao = i.value("raio_agressao", h.raioAgressao);
            h.raioDesistir = i.value("raio_desistir", h.raioDesistir);
            h.raioPerder = i.value("raio_perder", h.raioPerder);
            h.correr = i.value("correr", h.correr);
            h.curarAoVoltar = i.value("curar_ao_voltar", h.curarAoVoltar);
        }
        for (const Json& j : root.at("armas")) {
            WeaponDef w;
            w.id = j.at("id").get<std::string>();
            w.nome = j.value("nome", w.id);
            w.tipo = j.value("tipo", w.tipo);
            w.dano = j.value("dano", w.dano);
            w.alcance = j.value("alcance", w.alcance);
            w.angulo = j.value("angulo", w.angulo);
            w.recarga = j.value("recarga", w.recarga);
            w.custoEnergia = j.value("custo_energia", w.custoEnergia);
            w.travaGolpe = j.value("trava_golpe", w.travaGolpe);
            if (w.dano < 0.0f || w.alcance <= 0.0f || w.recarga < 0.0f) {
                if (err) *err = "combate.json: arma '" + w.id + "' com dano, alcance ou recarga inválidos";
                return false;
            }
            if (d.find(w.id)) {
                if (err) *err = "combate.json: arma duplicada: " + w.id;
                return false;
            }
            d.armas.push_back(std::move(w));
        }
        *this = std::move(d);
    } catch (const std::exception& e) {
        if (err) *err = std::string("combate.json inválido: ") + e.what();
        return false;
    }
    return true;
}

const WeaponDef* CombatDefs::find(const std::string& id) const {
    for (const auto& w : armas) {
        if (w.id == id) return &w;
    }
    return nullptr;
}

const WeaponDef& CombatDefs::weapon(const std::string& id) const {
    static const WeaponDef kPadrao{"punhos", "Punhos"};
    if (const WeaponDef* w = find(id)) return *w;
    return armas.empty() ? kPadrao : armas.front();
}

} // namespace warlock
