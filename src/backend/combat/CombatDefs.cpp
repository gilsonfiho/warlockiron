#include "combat/CombatDefs.hpp"

#include <algorithm>

#include "core/Math.hpp"

namespace warlock {

bool strikeAnimFromId(const std::string& id, StrikeAnim* out) {
    static const std::pair<const char*, StrikeAnim> kAnims[] = {
        {"jab", StrikeAnim::Jab},
        {"cross", StrikeAnim::Cross},
        {"chute", StrikeAnim::Chute},
        {"chute_giratorio", StrikeAnim::ChuteGiratorio},
        {"voadora", StrikeAnim::Voadora},
        {"corte", StrikeAnim::Corte},
        {"corte_pesado", StrikeAnim::CortePesado},
        {"corte_giratorio", StrikeAnim::CorteGiratorio},
        {"estocada", StrikeAnim::Estocada},
        {"tiro", StrikeAnim::Tiro},
        {"facada", StrikeAnim::Facada},
        {"esmagar", StrikeAnim::Esmagar},
        {"rajada", StrikeAnim::Rajada},
        {"feitico", StrikeAnim::Feitico},
    };
    for (const auto& [nome, a] : kAnims) {
        if (id == nome) {
            if (out) *out = a;
            return true;
        }
    }
    return false;
}

bool isWeaponStrike(StrikeAnim a) {
    return a == StrikeAnim::Corte || a == StrikeAnim::CortePesado || a == StrikeAnim::CorteGiratorio ||
           a == StrikeAnim::Estocada || a == StrikeAnim::Tiro || a == StrikeAnim::Facada ||
           a == StrikeAnim::Esmagar || a == StrikeAnim::Rajada || a == StrikeAnim::Feitico;
}

bool effectKindFromId(const std::string& id, EffectKind* out) {
    static const std::pair<const char*, EffectKind> kKinds[] = {
        {"dano", EffectKind::Dano},       {"choque", EffectKind::Choque}, {"dreno", EffectKind::Dreno},
        {"impacto", EffectKind::Impacto}, {"quebra_defesa", EffectKind::QuebraDefesa}, {"area", EffectKind::Area},
    };
    for (const auto& [nome, k] : kKinds) {
        if (id == nome) {
            if (out) *out = k;
            return true;
        }
    }
    return false;
}

namespace {
// Combos de uma lista JSON; false (com err) se algum for inválido.
bool readCombos(const Json& arr, const CombatDefs& d, std::vector<ComboDef>& out, std::string* err) {
    for (const Json& j : arr) {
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
        out.push_back(std::move(c));
    }
    return true;
}
} // namespace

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
            g.defesaPorPonto = r.value("defesa_por_ponto", g.defesaPorPonto);  // [armas]
            g.defesaMax = r.value("defesa_max", g.defesaMax);
            g.criticoMult = std::max(1.0f, r.value("critico_mult", g.criticoMult));  // [inventario]
            g.ritmoAcoes = std::max(0.1f, r.value("ritmo_acoes", g.ritmoAcoes));  // [#60]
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
            w.impulso = std::max(0.0f, j.value("impulso", w.impulso));  // [#82]
            w.estilo = j.value("estilo", std::string());  // [armas]
            if (j.contains("efeitos")) {  // [#94]
                for (const Json& e : j["efeitos"]) {
                    WeaponEffect we;
                    we.id = e.at("id").get<std::string>();
                    we.chance = clampf(e.value("chance", we.chance), 0.0f, 1.0f);
                    we.potencia = std::max(0.0f, e.value("potencia", we.potencia));
                    w.efeitos.push_back(std::move(we));
                }
            }
            if (j.contains("projetil")) {  // [#124]
                const Json& p = j["projetil"];
                w.projetil.tipo = p.value("tipo", std::string("flecha"));
                w.projetil.velocidade = p.value("velocidade", 0.0f);
                w.projetil.preparo = p.value("preparo", 0.0f);
                if (w.projetil.velocidade <= 0.0f || w.projetil.preparo < 0.0f) {
                    if (err) *err = "combate.json: arma '" + w.id + "' com projétil inválido";
                    return false;
                }
            }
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
        // [#94] efeitos de arma e tabela de raridades
        if (root.contains("efeitos")) {
            for (const Json& j : root.at("efeitos")) {
                EffectDef e;
                e.id = j.at("id").get<std::string>();
                e.nome = j.value("nome", e.id);
                e.descricao = j.value("descricao", std::string());
                const std::string kind = j.value("efeito", std::string("dano"));
                if (!effectKindFromId(kind, &e.tipoEfeito)) {
                    if (err) *err = "combate.json: efeito '" + e.id + "' com tipo desconhecido: " + kind;
                    return false;
                }
                e.tipo = j.value("tipo", e.tipo);
                e.duracao = std::max(0.0f, j.value("duracao", e.duracao));
                e.tick = std::max(0.05f, j.value("tick", e.tick));
                e.dano = std::max(0.0f, j.value("dano", e.dano));
                e.forca = std::max(0.0f, j.value("forca", e.forca));
                e.impulso = std::max(0.0f, j.value("impulso", e.impulso));
                e.raio = std::max(0.0f, j.value("raio", e.raio));
                if (j.contains("cor") && j["cor"].is_array() && j["cor"].size() >= 3) {
                    for (int i = 0; i < 3; ++i) e.cor[static_cast<size_t>(i)] = static_cast<uint8_t>(j["cor"][i].get<int>());
                }
                if (d.findEffect(e.id)) {
                    if (err) *err = "combate.json: efeito duplicado: " + e.id;
                    return false;
                }
                d.efeitos.push_back(std::move(e));
            }
        }
        for (const WeaponDef& w : d.armas) {
            for (const WeaponEffect& we : w.efeitos) {
                if (!d.findEffect(we.id)) {
                    if (err) *err = "combate.json: arma '" + w.id + "' com efeito inexistente: " + we.id;
                    return false;
                }
            }
        }
        if (root.contains("raridades")) {
            for (const Json& j : root.at("raridades")) {
                RarityBand b;
                b.id = j.at("id").get<std::string>();
                b.dpsMin = j.value("dps_min", b.dpsMin);
                b.dpsMax = j.value("dps_max", b.dpsMax);
                b.efeitosMax = j.value("efeitos_max", b.efeitosMax);
                b.valorMin = j.value("valor_min", b.valorMin);
                b.valorMax = j.value("valor_max", b.valorMax);
                b.nivelMax = j.value("nivel_max", b.nivelMax);
                d.raridades.push_back(std::move(b));
            }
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
                if (!strikeAnimFromId(anim, &s.anim)) {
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
        if (root.contains("combos") && !readCombos(root.at("combos"), d, d.combos, err)) return false;
        // [armas] estilos de luta por tipo de arma
        if (root.contains("estilos")) {
            for (const Json& j : root.at("estilos")) {
                StrikeStyle st;
                st.id = j.at("id").get<std::string>();
                st.regras = d.golpesRegras;
                st.regras.leve = j.value("leve", st.regras.leve);
                st.regras.forte = j.value("forte", st.regras.forte);
                st.regras.aereo = j.value("aereo", st.regras.aereo);
                if (j.contains("combos") && !readCombos(j.at("combos"), d, st.combos, err)) return false;
                for (const std::string* id : {&st.regras.leve, &st.regras.forte, &st.regras.aereo}) {
                    if (!d.findStrike(*id)) {
                        if (err) *err = "combate.json: estilo '" + st.id + "' aponta para golpe inexistente: " + *id;
                        return false;
                    }
                }
                if (d.findStyle(st.id)) {
                    if (err) *err = "combate.json: estilo duplicado: " + st.id;
                    return false;
                }
                d.estilos.push_back(std::move(st));
            }
        }
        for (const WeaponDef& w : d.armas) {
            if (!w.estilo.empty() && !d.findStyle(w.estilo)) {
                if (err) *err = "combate.json: arma '" + w.id + "' com estilo inexistente: " + w.estilo;
                return false;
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

const StrikeStyle* CombatDefs::findStyle(const std::string& id) const {
    if (id.empty()) return nullptr;
    for (const auto& s : estilos) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

const EffectDef* CombatDefs::findEffect(const std::string& id) const {
    for (const auto& e : efeitos) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

const RarityBand* CombatDefs::findRarity(const std::string& id) const {
    for (const auto& r : raridades) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

const WeaponDef& CombatDefs::weapon(const std::string& id) const {
    static const WeaponDef kPadrao{"punhos", "Punhos"};
    if (const WeaponDef* w = find(id)) return *w;
    return armas.empty() ? kPadrao : armas.front();
}

} // namespace warlock
