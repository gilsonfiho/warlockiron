#include "glossary/Glossary.hpp"

#include <cstdio>

#include "core/Utf8.hpp"
#include "world/GameData.hpp"

namespace warlock {

namespace {
const char* kOculto = "???";

std::string damageTypeName(const std::string& t) {
    if (t == "fisico") return "Físico";
    if (t == "energia") return "Energia";
    if (t == "arcano") return "Arcano";
    return t;
}

std::string percent(float v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(v * 100.0f + (v >= 0 ? 0.5f : -0.5f)));
    return buf;
}

std::string joinList(const std::vector<std::string>& v, const std::string& vazio) {
    if (v.empty()) return vazio;
    std::string out;
    for (size_t i = 0; i < v.size(); ++i) out += (i ? ", " : "") + v[i];
    return out;
}

bool dropsItem(const DropDatabase& drops, const std::string& tabela, const std::string& item) {
    const DropTable* t = drops.find(tabela);
    if (!t) return false;
    for (const DropEntry& e : t->itens) {
        if (e.item == item) return true;
    }
    return false;
}
} // namespace

const char* mobOriginLabel(MobOrigin o) {
    switch (o) {
    case MobOrigin::Arcano: return "Arcano";
    case MobOrigin::Tecnologico: return "Tecnológico";
    case MobOrigin::Hibrido: return "Híbrido";
    }
    return "Híbrido";
}

const char* mobTypeLabel(MobType t) {
    switch (t) {
    case MobType::CriaturaMagica: return "Criatura mágica";
    case MobType::Drone: return "Drone";
    case MobType::Robo: return "Robô";
    case MobType::Mutante: return "Mutante";
    case MobType::Fera: return "Fera";
    case MobType::Humanoide: return "Humanoide";
    }
    return "";
}

std::string foldSearch(const std::string& s) {
    std::string out;
    for (uint32_t c : utf8Decode(s)) {
        if (c >= 'A' && c <= 'Z') c += 32;
        else if ((c >= 0xC0 && c <= 0xC5) || (c >= 0xE0 && c <= 0xE5)) c = 'a';
        else if (c == 0xC7 || c == 0xE7) c = 'c';
        else if ((c >= 0xC8 && c <= 0xCB) || (c >= 0xE8 && c <= 0xEB)) c = 'e';
        else if ((c >= 0xCC && c <= 0xCF) || (c >= 0xEC && c <= 0xEF)) c = 'i';
        else if ((c >= 0xD2 && c <= 0xD6) || (c >= 0xF2 && c <= 0xF6)) c = 'o';
        else if ((c >= 0xD9 && c <= 0xDC) || (c >= 0xF9 && c <= 0xFC)) c = 'u';
        else if (c == 0xD1 || c == 0xF1) c = 'n';
        out += utf8Encode(c);
    }
    return out;
}

bool Glossary::discoverMob(const std::string& id) { return !id.empty() && mobs_.insert(id).second; }
bool Glossary::discoverItem(const std::string& id) { return !id.empty() && itens_.insert(id).second; }

void Glossary::clear() {
    mobs_.clear();
    itens_.clear();
}

Json Glossary::toJson() const {
    return Json{{"mobs", std::vector<std::string>(mobs_.begin(), mobs_.end())},
                {"itens", std::vector<std::string>(itens_.begin(), itens_.end())}};
}

void Glossary::fromJson(const Json& j) {
    clear();
    if (!j.is_object()) return;
    for (const char* chave : {"mobs", "itens"}) {
        if (!j.contains(chave) || !j[chave].is_array()) continue;
        for (const Json& v : j[chave]) {
            if (v.is_string()) (chave[0] == 'm' ? mobs_ : itens_).insert(v.get<std::string>());
        }
    }
}

std::vector<GlossaryEntry> Glossary::entries(const GameData& data, GlossaryCategory cat,
                                             const std::string& busca) const {
    const std::string filtro = foldSearch(busca);
    auto passa = [&](const GlossaryEntry& e) {
        return filtro.empty() || (e.revelado && foldSearch(e.nome).find(filtro) != std::string::npos);
    };
    std::vector<GlossaryEntry> out;
    if (cat == GlossaryCategory::Mobs) {
        for (const MobDef& m : data.mobs.all()) {
            GlossaryEntry e;
            e.id = m.id;
            e.categoria = cat;
            e.revelado = knowsMob(m.id);
            if (!e.revelado) {
                e.nome = kOculto;
                if (passa(e)) out.push_back(std::move(e));
                continue;
            }
            e.nome = m.nome;
            e.descricao = m.descricao;
            e.detalhes.emplace_back("Nível", std::to_string(m.nivel));
            e.detalhes.emplace_back("Tipo", mobTypeLabel(m.tipo));
            e.detalhes.emplace_back("Origem", mobOriginLabel(m.origem));  // [fendas]
            const District* d = data.cidade.findDistrict(m.distrito);
            if (!d) d = data.eldoria.cidade.findDistrict(m.distrito);  // [#82] regiões de Eldoria
            e.detalhes.emplace_back("Distrito", d ? d->nome : m.distrito);
            std::vector<std::string> fraquezas, resistencias;
            if (const RaceDef* r = data.racas.find(m.raca)) {
                for (const auto& [tipo, v] : r->combate.resistencias) {
                    if (v < 0.0f) fraquezas.push_back(damageTypeName(tipo) + " " + percent(-v));
                    else if (v > 0.0f) resistencias.push_back(damageTypeName(tipo) + " " + percent(v));
                }
            }
            e.detalhes.emplace_back("Fraquezas", joinList(fraquezas, "nenhuma"));
            e.detalhes.emplace_back("Resistências", joinList(resistencias, "nenhuma"));
            // [#82] como ele luta: arma, alcance e o que muda no comportamento
            if (const WeaponDef* w = data.combate.find(m.arma)) {
                std::string ataque = w->nome + " (" + damageTypeName(w->tipo) + ")";
                if (w->alcance >= 5.0f) ataque += ", à distância";
                else if (w->impulso > 0.0f) ataque += ", investe contra o alvo";
                e.detalhes.emplace_back("Ataque", ataque);
            }
            if (m.defesa > 0.0f) e.detalhes.emplace_back("Defesa", std::to_string(static_cast<int>(m.defesa)));
            std::vector<std::string> drops;
            int ocultos = 0;
            if (const DropTable* t = data.drops.find(m.drops)) {
                for (const DropEntry& de : t->itens) {
                    const ItemDef* it = data.itens.find(de.item);
                    if (!it) continue;
                    if (knowsItem(de.item)) drops.push_back(it->nome);
                    else ++ocultos;
                }
            }
            if (ocultos > 0) drops.push_back(std::to_string(ocultos) + " desconhecido" + (ocultos > 1 ? "s" : ""));
            e.detalhes.emplace_back("Drops", joinList(drops, "nenhum"));
            if (passa(e)) out.push_back(std::move(e));
        }
    } else if (cat == GlossaryCategory::Cronicas) {
        for (const LoreEntry& l : data.lore.entries()) {
            GlossaryEntry e;
            e.id = l.id;
            e.categoria = cat;
            e.revelado = true;
            e.nome = l.nome;
            if (l.ref == LoreRef::Raca) {
                if (const RaceDef* r = data.racas.find(l.refId)) e.nome = r->nome;
            } else if (l.ref == LoreRef::Faccao) {
                if (const FactionDef* f = data.faccoes.find(l.refId)) e.nome = f->nome;
            } else if (l.ref == LoreRef::Distrito) {
                if (const District* d = data.cidade.findDistrict(l.refId)) e.nome = d->nome;
            }
            if (e.nome.empty()) e.nome = l.refId;
            e.subtitulo = l.subtitulo;
            e.lado = l.lado;
            e.descricao = l.texto;
            e.detalhes = l.detalhes;
            if (const RealmDef* m = data.mundos.findByLore(l.id)) {  // [eldoria] mundo visitado ou não
                const bool visitado = mundosVisitados_ && mundosVisitados_->count(m->id) > 0;
                const RealmTexts& t = data.mundos.texts();
                e.detalhes.emplace_back(t.glossarioRotulo, visitado ? t.glossarioVisitado : t.glossarioNaoVisitado);
            }
            if (passa(e)) out.push_back(std::move(e));
        }
    } else {
        for (const ItemDef& it : data.itens.all()) {
            GlossaryEntry e;
            e.id = it.id;
            e.categoria = cat;
            e.revelado = knowsItem(it.id);
            if (!e.revelado) {
                e.nome = kOculto;
                if (passa(e)) out.push_back(std::move(e));
                continue;
            }
            e.nome = it.nome;
            e.descricao = it.descricao;
            e.detalhes.emplace_back("Tipo", itemTypeName(it.tipo));
            e.detalhes.emplace_back("Raridade", rarityName(it.raridade));
            std::vector<std::string> quem;
            bool algumOculto = false;
            for (const MobDef& m : data.mobs.all()) {
                if (!dropsItem(data.drops, m.drops, it.id)) continue;
                if (knowsMob(m.id)) quem.push_back(m.nome);
                else algumOculto = true;
            }
            if (algumOculto) quem.push_back("???");
            e.detalhes.emplace_back("Derrubado por", joinList(quem, "nenhum mob"));
            if (passa(e)) out.push_back(std::move(e));
        }
    }
    return out;
}

int Glossary::known(const GameData& data, GlossaryCategory cat) const {
    int n = 0;
    if (cat == GlossaryCategory::Cronicas) return total(data, cat);
    if (cat == GlossaryCategory::Mobs) {
        for (const MobDef& m : data.mobs.all()) n += knowsMob(m.id) ? 1 : 0;
    } else {
        for (const ItemDef& it : data.itens.all()) n += knowsItem(it.id) ? 1 : 0;
    }
    return n;
}

int Glossary::total(const GameData& data, GlossaryCategory cat) const {
    if (cat == GlossaryCategory::Cronicas) return static_cast<int>(data.lore.entries().size());
    return static_cast<int>(cat == GlossaryCategory::Mobs ? data.mobs.all().size() : data.itens.all().size());
}

} // namespace warlock
