#include "ability/AbilityView.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace warlock {

namespace {
// 2.50 -> "2,5"; 6.00 -> "6"
std::string num(float v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(v));
    std::string s = buf;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

std::string pct(float fracao) { return num(fracao * 100.0f) + "%"; }

std::string comSinal(float mult) { return (mult >= 1.0f ? "+" : "-") + pct(std::fabs(mult - 1.0f)); }

const char* tipoNome(const std::string& tipo) {
    if (tipo == "fisico") return "físico";
    if (tipo == "energia") return "de energia";
    return "arcano";
}
} // namespace

AbilityIcon abilityIcon(const AbilityDef& a) {
    const AbilityEffect& f = a.efeito;
    if (a.tipo == AbilityKind::Passiva) {
        if (a.classe.empty()) return AbilityIcon::Passiva;
        if (f.multDano != 1.0f) return AbilityIcon::Golpe;
        if (f.multHabilidade != 1.0f) return AbilityIcon::Area;
        if (f.critico > 0.0f) return AbilityIcon::Marca;
        if (f.multVelocidade != 1.0f) return AbilityIcon::Avanco;
        if (f.regenVida > 0.0f) return AbilityIcon::Cura;
        if (f.reducaoDano > 0.0f || f.vidaMax > 0.0f) return AbilityIcon::Defesa;
        if (f.energiaMax > 0.0f || f.regenEnergia > 0.0f || f.multXp != 1.0f) return AbilityIcon::Bonus;
        return AbilityIcon::Passiva;
    }
    if (f.impulso >= 10.0f) return AbilityIcon::Avanco;
    if (f.marca > 0.0f && f.raio <= 0.0f) return AbilityIcon::Marca;
    if (f.temAlvo()) {
        if (f.raio > 0.0f) return AbilityIcon::Area;
        return f.alcance >= 7.0f ? AbilityIcon::Tiro : AbilityIcon::Golpe;
    }
    if (f.cura > 0.0f) return AbilityIcon::Cura;
    if (f.invulneravel || f.reducaoDano >= 0.25f) return AbilityIcon::Defesa;
    return AbilityIcon::Bonus;
}

std::vector<std::string> abilityLines(const AbilityDef& a, const AbilityRules& regras, const CombatDefs& combate, int nivel,
                                      float multHabilidade) {
    std::vector<std::string> out;
    const AbilityEffect& f = a.efeito;
    if (f.dano > 0.0f) {
        const float escala = 1.0f + regras.escalaPorNivel * static_cast<float>(std::max(0, nivel - 1));
        out.push_back(std::string("Dano ") + tipoNome(f.tipoDano) + ": " + std::to_string(std::lround(f.dano * escala * multHabilidade)));
    }
    if (f.temAlvo()) {
        if (f.raio > 0.0f) out.push_back("Atinge todos em " + num(f.raio) + " m");
        else out.push_back("Alcance à frente: " + num(f.alcance) + " m");
    }
    if (f.atordoa > 0.0f) out.push_back("Atordoa por " + num(f.atordoa) + " s");
    for (const AbilityStatus& s : f.aplica) {
        if (const EffectDef* e = combate.findEffect(s.efeito)) out.push_back("Efeito: " + e->nome);
    }
    if (f.marca > 0.0f) {
        out.push_back("Alvos levam +" + pct(f.marca) + " de dano por " + num(f.duracao > 0.0f ? f.duracao : regras.marcaPadrao) + " s");
    }
    if (f.impulso > 0.0f) out.push_back("Avança para a frente");
    if (f.cura > 0.0f) out.push_back("Cura " + num(f.cura) + " de vida");
    if (f.energia > 0.0f) out.push_back("Devolve " + num(f.energia) + " de energia");
    const std::string tempo = f.duracao > 0.0f ? " por " + num(f.duracao) + " s" : std::string();
    if (f.invulneravel) out.push_back("Invulnerável" + tempo);
    if (f.multDano != 1.0f) out.push_back(comSinal(f.multDano) + " de dano causado" + tempo);
    if (f.reducaoDano > 0.0f) out.push_back("-" + pct(f.reducaoDano) + " de dano recebido" + tempo);
    if (f.multVelocidade != 1.0f) out.push_back(comSinal(f.multVelocidade) + " de velocidade" + tempo);
    if (f.regenVida > 0.0f) out.push_back("+" + num(f.regenVida) + " de vida por segundo" + tempo);
    if (f.regenEnergia > 0.0f) out.push_back("+" + num(f.regenEnergia) + " de energia por segundo" + tempo);
    if (f.vidaMax > 0.0f) out.push_back("+" + num(f.vidaMax) + " de vida máxima");
    if (f.energiaMax > 0.0f) out.push_back("+" + num(f.energiaMax) + " de energia máxima");
    if (f.critico > 0.0f) out.push_back("+" + pct(f.critico) + " de chance de crítico nos golpes");
    if (f.multHabilidade != 1.0f) out.push_back(comSinal(f.multHabilidade) + " de dano das habilidades");
    if (f.multCusto != 1.0f) out.push_back(comSinal(f.multCusto) + " de custo das habilidades");
    if (f.multRecarga != 1.0f) out.push_back(comSinal(f.multRecarga) + " de recarga das habilidades");
    if (f.multXp != 1.0f) out.push_back(comSinal(f.multXp) + " de XP");
    return out;
}

} // namespace warlock
