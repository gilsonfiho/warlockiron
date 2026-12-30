#include "item/ItemView.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace warlock {

const char* categoriaNome(Categoria c) {
    static const char* nomes[] = {"Tudo", "Armas", "Armaduras", "Implantes", "Consumíveis", "Materiais", "Missão"};
    return nomes[static_cast<int>(c)];
}

const char* ordemNome(Ordem o) {
    static const char* nomes[] = {"Espaço", "Raridade", "Tipo", "Peso", "Valor", "Recentes"};
    return nomes[static_cast<int>(o)];
}

bool inCategory(const ItemDef& d, Categoria c) {
    switch (c) {
    case Categoria::Tudo: return true;
    case Categoria::Armas: return d.tipo == ItemType::Arma;
    case Categoria::Armaduras: return d.tipo == ItemType::Armadura;
    case Categoria::Implantes:
        return d.tipo == ItemType::Implante || d.tipo == ItemType::Acessorio || d.tipo == ItemType::Tecnomagia;
    case Categoria::Consumiveis: return d.tipo == ItemType::Consumivel;
    case Categoria::Materiais: return d.tipo == ItemType::Material;
    case Categoria::Missao: return d.tipo == ItemType::Chave;
    }
    return false;
}

std::string foldText(const std::string& s) {
    // Mapa dos acentos do português (UTF-8 de 2 bytes começando em 0xC3) para a letra base.
    static const struct {
        unsigned char b;
        char l;
    } mapa[] = {{0xA0, 'a'}, {0xA1, 'a'}, {0xA2, 'a'}, {0xA3, 'a'}, {0xA4, 'a'}, {0xA7, 'c'}, {0xA8, 'e'}, {0xA9, 'e'},
                {0xAA, 'e'}, {0xAB, 'e'}, {0xAC, 'i'}, {0xAD, 'i'}, {0xAE, 'i'}, {0xAF, 'i'}, {0xB1, 'n'}, {0xB2, 'o'},
                {0xB3, 'o'}, {0xB4, 'o'}, {0xB5, 'o'}, {0xB6, 'o'}, {0xB9, 'u'}, {0xBA, 'u'}, {0xBB, 'u'}, {0xBC, 'u'}};
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0xC3 && i + 1 < s.size()) {
            const unsigned char n = static_cast<unsigned char>(s[i + 1]);
            const unsigned char m = (n >= 0x80 && n < 0xA0) ? static_cast<unsigned char>(n + 0x20) : n;  // maiúscula -> minúscula
            bool achou = false;
            for (const auto& e : mapa) {
                if (e.b == m) {
                    out += e.l;
                    achou = true;
                    break;
                }
            }
            if (achou) ++i;
            else out += static_cast<char>(c);
        } else {
            out += static_cast<char>(std::tolower(c));
        }
    }
    return out;
}

namespace {
bool matches(const ItemDef& d, const std::string& busca) {
    if (busca.empty()) return true;
    return foldText(d.nome).find(foldText(busca)) != std::string::npos;
}
} // namespace

int categoryCount(const Inventory& inv, Categoria c, const std::string& busca) {
    int n = 0;
    for (const ItemStack& s : inv.slots()) {
        const ItemDef* d = s.empty() || !inv.registry() ? nullptr : inv.registry()->find(s.id);
        if (d && inCategory(*d, c) && matches(*d, busca)) ++n;
    }
    return n;
}

std::vector<int> filterSlots(const Inventory& inv, const ViewQuery& q) {
    std::vector<int> out;
    const ItemRegistry* reg = inv.registry();
    if (!reg) return out;
    for (int i = 0; i < inv.capacidade(); ++i) {
        const ItemStack& s = inv.slot(i);
        const ItemDef* d = s.empty() ? nullptr : reg->find(s.id);
        if (d && inCategory(*d, q.categoria) && matches(*d, q.busca)) out.push_back(i);
    }
    auto def = [&](int i) { return reg->find(inv.slot(i).id); };
    // Chave de ordenação: "maior primeiro" para raridade/peso/valor/recentes; desempate pelo espaço.
    auto chave = [&](int i) -> double {
        const ItemDef& d = *def(i);
        const double qtd = inv.slot(i).qtd;
        switch (q.ordem) {
        case Ordem::Raridade: return static_cast<double>(d.raridade);
        case Ordem::Tipo: return -static_cast<double>(d.tipo);  // menor tipo primeiro
        case Ordem::Peso: return d.pesoEfetivo() * qtd;
        case Ordem::Valor: return d.valor * qtd;
        case Ordem::Recentes: return inv.acquired(d.id);
        case Ordem::Espaco: return -static_cast<double>(i);
        }
        return 0.0;
    };
    const bool inverte = q.decrescente;
    std::stable_sort(out.begin(), out.end(), [&](int a, int b) {
        const double ka = chave(a), kb = chave(b);
        if (ka != kb) return inverte ? ka < kb : ka > kb;
        if (q.ordem == Ordem::Raridade || q.ordem == Ordem::Tipo) {  // empate: pelo nome
            const std::string na = foldText(def(a)->nome), nb = foldText(def(b)->nome);
            if (na != nb) return na < nb;
        }
        return a < b;
    });
    if (q.ordem == Ordem::Espaco) {  // ordem natural da mochila
        std::sort(out.begin(), out.end());
        if (inverte) std::reverse(out.begin(), out.end());
    }
    return out;
}

int resolveSelection(const std::vector<int>& visiveis, int preferido) {
    if (visiveis.empty()) return -1;
    if (std::find(visiveis.begin(), visiveis.end(), preferido) != visiveis.end()) return preferido;
    int melhor = visiveis.front();
    for (int v : visiveis) {
        if (std::abs(v - preferido) < std::abs(melhor - preferido)) melhor = v;
    }
    return melhor;
}

std::vector<StatDelta> compareBonus(const ItemBonus& novo, const ItemBonus* atual) {
    std::vector<StatDelta> out;
    for (int i = 0; i < kStats; ++i) {
        const Stat s = static_cast<Stat>(i);
        const float n = novo.get(s);
        const float a = atual ? atual->get(s) : 0.0f;
        if (n == 0.0f && a == 0.0f) continue;
        out.push_back({s, n, a, n - a});
    }
    return out;
}

const ItemDef* equippedFor(const Inventory& inv, const ItemDef& d) {
    if (!d.equipavel() || !inv.registry()) return nullptr;
    const ItemStack& e = inv.equipped(d.slot);
    return e.empty() ? nullptr : inv.registry()->find(e.id);
}

std::string formatStat(Stat s, float v, bool comSinal) {
    char buf[48];
    const bool pct = statIsPercent(s);
    const float x = pct ? v * 100.0f : v;
    const char* sufixo = pct ? "%" : (s == Stat::Regeneracao ? "/s" : "");
    const char* sinal = comSinal && x > 0.0f ? "+" : "";
    if (std::fabs(x - std::round(x)) < 0.05f) std::snprintf(buf, sizeof(buf), "%s%d%s", sinal, static_cast<int>(std::round(x)), sufixo);
    else std::snprintf(buf, sizeof(buf), "%s%.1f%s", sinal, static_cast<double>(x), sufixo);
    return buf;
}

std::string usedInText(const ItemRegistry& reg, const ItemDef& d, int max) {
    std::vector<std::string> nomes;
    for (const ItemRecipe* r : reg.recipesUsing(d.id)) {
        const ItemDef* saida = reg.find(r->saida.id);
        const std::string nome = saida ? saida->nome : r->saida.id;
        if (std::find(nomes.begin(), nomes.end(), nome) == nomes.end()) nomes.push_back(nome);
    }
    const int total = static_cast<int>(nomes.size());
    const int mostra = max > 0 ? std::min(max, total) : total;
    std::string out;
    for (int i = 0; i < mostra; ++i) out += (i ? ", " : "") + nomes[static_cast<size_t>(i)];
    if (mostra < total) out += " e mais " + std::to_string(total - mostra);
    return out;
}

std::string quantitiesText(const ItemRegistry& reg, const std::vector<ItemQuantity>& itens) {
    std::string out;
    for (const ItemQuantity& q : itens) {
        const ItemDef* d = reg.find(q.id);
        out += (out.empty() ? "" : ", ") + std::to_string(q.qtd) + "x " + (d ? d->nome : q.id);
    }
    return out;
}

std::vector<std::string> functionLines(const ItemDef& d, const AbilityDatabase* habilidades) {
    std::vector<std::string> out;
    for (int i = 0; i < kStats; ++i) {
        const Stat s = static_cast<Stat>(i);
        if (const float v = d.bonus.get(s); v != 0.0f) out.push_back(formatStat(s, v, true) + " " + statName(s));
    }
    const ItemEffect& e = d.efeito;
    auto num = [](float v) { return std::to_string(static_cast<int>(std::round(v))); };
    if (e.vida > 0.0f) out.push_back("Restaura " + num(e.vida) + " de vida");
    if (e.energia > 0.0f) out.push_back("Restaura " + num(e.energia) + " de energia");
    if (const AbilityDef* a = habilidades && !e.habilidade.empty() ? habilidades->find(e.habilidade) : nullptr) out.push_back(a->descricao);
    if (e.antidoto) out.push_back("Remove marcas e atordoamento");
    if (e.tinge) out.push_back("Pinta as peças de armadura vestidas");
    if (e.limpaTinta) out.push_back("Tira a tinta das peças vestidas");
    return out;
}

std::vector<int> filterRecipes(const Inventory& inv, const RecipeQuery& q, int nivel) {
    std::vector<int> out;
    const ItemRegistry* reg = inv.registry();
    if (!reg) return out;
    const std::vector<ItemRecipe>& rs = reg->receitas();
    for (size_t i = 0; i < rs.size(); ++i) {
        const ItemDef* saida = reg->find(rs[i].saida.id);
        if (!saida || !inCategory(*saida, q.categoria)) continue;
        bool acha = matches(*saida, q.busca);
        for (const ItemQuantity& e : rs[i].entradas) {
            const ItemDef* d = acha ? nullptr : reg->find(e.id);
            acha = acha || (d && matches(*d, q.busca));
        }
        if (acha && (!q.soPossiveis || inv.canCraft(rs[i], nivel, q.forja))) out.push_back(static_cast<int>(i));
    }
    if (q.forja) {  // [forja]
        auto grupo = [&](int i) {
            const ItemRecipe& r = rs[static_cast<size_t>(i)];
            const auto& racas = reg->find(r.saida.id)->requisitos.racas;
            if (!racas.empty() && std::find(racas.begin(), racas.end(), q.raca) == racas.end()) return 2;
            return r.ferreiro ? 0 : 1;
        };
        std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return grupo(a) < grupo(b); });
    }
    return out;
}

int loadLevel(float f, const InventoryConfig& cfg) {
    if (f > cfg.pesoCritico) return 2;
    if (f > cfg.pesoAviso) return 1;
    return 0;
}

} // namespace warlock
