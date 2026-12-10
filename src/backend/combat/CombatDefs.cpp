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
        // [golpes] golpes, combos e quais saem de cada botão
        if (root.contains("golpes_regras")) {
            const Json& g = root["golpes_regras"];
            StrikeRules& r = d.golpesRegras;
            r.leve = g.value("leve", r.leve);
            r.forte = g.value("forte", r.forte);
            r.aereo = g.value("aereo", r.aereo);
            r.janelaCombo = g.value("janela_combo", r.janelaCombo);
            r.bufferEntrada = g.value("buffer_entrada", r.bufferEntrada);
        }
        if (root.contains("golpes")) {
            for (const Json& j : root.at("golpes")) {
                StrikeDef s;
                s.id = j.at("id").get<std::string>();
                s.nome = j.value("nome", s.id);
                const std::string anim = j.value("anim", std::string("jab"));
                if (anim == "jab") s.anim = StrikeAnim::Jab;
                else if (anim == "cross") s.anim = StrikeAnim::Cross;
                else if (anim == "chute") s.anim = StrikeAnim::Chute;
                else if (anim == "chute_giratorio") s.anim = StrikeAnim::ChuteGiratorio;
                else if (anim == "voadora") s.anim = StrikeAnim::Voadora;
                else {
                    if (err) *err = "combate.json: golpe '" + s.id + "' com anim desconhecida: " + anim;
                    return false;
                }
                s.multDano = j.value("mult_dano", s.multDano);
                s.multRecarga = j.value("mult_recarga", s.multRecarga);
                s.multCusto = j.value("mult_custo", s.multCusto);
                s.multTrava = j.value("mult_trava", s.multTrava);
                s.alcanceExtra = j.value("alcance_extra", s.alcanceExtra);
                s.angulo = j.value("angulo", s.angulo);
                s.atordoa = j.value("atordoa", s.atordoa);
                s.impulso = j.value("impulso", s.impulso);
                if (s.multDano < 0.0f || s.multRecarga <= 0.0f || s.multCusto < 0.0f) {
                    if (err) *err = "combate.json: golpe '" + s.id + "' com multiplicadores inválidos";
                    return false;
                }
                if (d.findStrike(s.id)) {
                    if (err) *err = "combate.json: golpe duplicado: " + s.id;
                    return false;
                }
                d.golpes.push_back(std::move(s));
            }
        }
        if (root.contains("combos")) {
            for (const Json& j : root.at("combos")) {
                ComboDef c;
                c.id = j.at("id").get<std::string>();
                c.nome = j.value("nome", c.id);
                c.golpe = j.at("golpe").get<std::string>();
                for (const Json& e : j.at("sequencia")) {
                    const std::string t = e.get<std::string>();
                    if (t == "leve") c.sequencia.push_back(AttackInput::Leve);
                    else if (t == "forte") c.sequencia.push_back(AttackInput::Forte);
                    else {
                        if (err) *err = "combate.json: combo '" + c.id + "' com entrada inválida: " + t;
                        return false;
                    }
                }
                if (c.sequencia.size() < 2 || !d.findStrike(c.golpe)) {
                    if (err) *err = "combate.json: combo '" + c.id + "' precisa de 2+ entradas e de um golpe existente";
                    return false;
                }
                d.combos.push_back(std::move(c));
            }
        }
        for (const std::string* id : {&d.golpesRegras.leve, &d.golpesRegras.forte, &d.golpesRegras.aereo}) {
            if (!d.golpes.empty() && !d.findStrike(*id)) {
                if (err) *err = "combate.json: golpes_regras aponta para golpe inexistente: " + *id;
                return false;
            }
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

const StrikeDef* CombatDefs::findStrike(const std::string& id) const {
    for (const auto& s : golpes) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

const WeaponDef& CombatDefs::weapon(const std::string& id) const {
    static const WeaponDef kPadrao{"punhos", "Punhos"};
    if (const WeaponDef* w = find(id)) return *w;
    return armas.empty() ? kPadrao : armas.front();
}

} // namespace warlock
