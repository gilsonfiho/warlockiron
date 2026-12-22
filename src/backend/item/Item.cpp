#include "item/Item.hpp"

#include <algorithm>
#include <stdexcept>

namespace warlock {

namespace {
struct Nome {
    const char* id;
    const char* nome;
};

constexpr Nome kTipos[] = {
    {"arma", "Arma"},           {"armadura", "Armadura"},     {"implante", "Implante"},
    {"acessorio", "Acessório"}, {"consumivel", "Consumível"}, {"material", "Material"},
    {"chave", "Item de missão"}, {"tecnomagia", "Tecnomagia"},
};
constexpr Nome kMundos[] = {
    {"", "—"}, {"vertice", "Vértice"}, {"eldoria", "Eldoria"}, {"hibrido", "Híbrido"},
};
struct StatInfo {
    const char* nome;
    bool pct;
};
constexpr StatInfo kStatInfo[kStats] = {
    {"Dano", false},          {"Defesa", false},         {"Vida máxima", false},   {"Energia máxima", false},
    {"Velocidade", true},     {"Chance crítica", true},  {"Regeneração", false},   {"Resist. física", true},
    {"Resist. energia", true}, {"Resist. arcana", true},
};
constexpr Nome kSlots[] = {
    {"arma", "Arma"},         {"cabeca", "Cabeça"},     {"torso", "Torso"},
    {"pernas", "Pernas"},     {"implante", "Implante"}, {"acessorio", "Acessório"},
    {"", "—"},
};
constexpr Nome kRaridades[] = {
    {"comum", "Comum"}, {"incomum", "Incomum"}, {"raro", "Raro"}, {"epico", "Épico"}, {"lendario", "Lendário"},
};

template <typename E, size_t N>
E fromId(const Nome (&tabela)[N], const std::string& id, E padrao) {
    for (size_t i = 0; i < N; ++i) {
        if (id == tabela[i].id) return static_cast<E>(i);
    }
    return padrao;
}

// Como fromId, mas um id desconhecido é erro de dados (devolve false).
template <typename E, size_t N>
bool strictId(const Nome (&tabela)[N], const std::string& id, E& out) {
    for (size_t i = 0; i < N; ++i) {
        if (id == tabela[i].id) {
            out = static_cast<E>(i);
            return true;
        }
    }
    return false;
}

std::vector<ItemQuantity> readKit(const Json& arr) {
    std::vector<ItemQuantity> kit;
    if (!arr.is_array()) return kit;
    for (const Json& k : arr) kit.push_back({k.at("item").get<std::string>(), k.value("qtd", 1)});
    return kit;
}
} // namespace

const char* statName(Stat s) { return kStatInfo[static_cast<int>(s)].nome; }
bool statIsPercent(Stat s) { return kStatInfo[static_cast<int>(s)].pct; }

float ItemBonus::get(Stat s) const {
    switch (s) {
    case Stat::Dano: return dano;
    case Stat::Defesa: return defesa;
    case Stat::Vida: return vida;
    case Stat::Energia: return energia;
    case Stat::Velocidade: return velocidade;
    case Stat::Critico: return critico;
    case Stat::Regeneracao: return regeneracao;
    case Stat::ResFisico: return resFisico;
    case Stat::ResEnergia: return resEnergia;
    case Stat::ResArcano: return resArcano;
    }
    return 0.0f;
}

void ItemBonus::set(Stat s, float v) {
    switch (s) {
    case Stat::Dano: dano = v; break;
    case Stat::Defesa: defesa = v; break;
    case Stat::Vida: vida = v; break;
    case Stat::Energia: energia = v; break;
    case Stat::Velocidade: velocidade = v; break;
    case Stat::Critico: critico = v; break;
    case Stat::Regeneracao: regeneracao = v; break;
    case Stat::ResFisico: resFisico = v; break;
    case Stat::ResEnergia: resEnergia = v; break;
    case Stat::ResArcano: resArcano = v; break;
    }
}

ItemBonus& ItemBonus::operator+=(const ItemBonus& o) {
    for (int i = 0; i < kStats; ++i) {
        const Stat st = static_cast<Stat>(i);
        set(st, get(st) + o.get(st));
    }
    return *this;
}

bool ItemBonus::empty() const {
    for (int i = 0; i < kStats; ++i) {
        if (get(static_cast<Stat>(i)) != 0.0f) return false;
    }
    return true;
}

const char* itemTypeId(ItemType t) { return kTipos[static_cast<int>(t)].id; }
const char* itemTypeName(ItemType t) { return kTipos[static_cast<int>(t)].nome; }
const char* equipSlotId(EquipSlot s) { return kSlots[static_cast<int>(s)].id; }
const char* equipSlotName(EquipSlot s) { return kSlots[static_cast<int>(s)].nome; }
const char* rarityName(Rarity r) { return kRaridades[static_cast<int>(r)].nome; }
const char* itemWorldId(ItemWorld w) { return kMundos[static_cast<int>(w)].id; }
const char* itemWorldName(ItemWorld w) { return kMundos[static_cast<int>(w)].nome; }
EquipSlot equipSlotFromId(const std::string& id) {
    if (id.empty()) return EquipSlot::Nenhum;
    return fromId(kSlots, id, EquipSlot::Nenhum);
}

std::vector<ItemQuantity> InventoryConfig::kitInicial(const std::string& racaId) const {
    std::vector<ItemQuantity> kit = kitPadrao;
    for (const auto& [raca, itens] : kitPorRaca) {
        if (raca == racaId) kit.insert(kit.end(), itens.begin(), itens.end());
    }
    return kit;
}

bool ItemRegistry::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

namespace {
constexpr float kRecargaPadrao = 3.0f;  // s entre usos quando o item não diz (evita gastar a pilha num clique)

// Lê um item de itens.json. Tipo, slot, raridade e mundo desconhecidos são erro (nada de
// cair em "material" em silêncio): o carregamento falha dizendo qual item e qual campo.
ItemDef parseItem(const Json& j) {
    ItemDef d;
    d.id = j.at("id").get<std::string>();
    if (d.id.empty()) throw std::runtime_error("item sem id");
    auto invalido = [&](const char* campo, const std::string& valor) {
        return std::runtime_error("item '" + d.id + "': " + campo + " inválido '" + valor + "'");
    };
    d.nome = j.value("nome", d.id);
    d.descricao = j.value("descricao", "");
    const std::string tipo = j.value("tipo", "material");
    if (!strictId(kTipos, tipo, d.tipo)) throw invalido("tipo", tipo);
    const std::string slot = j.value("slot", "");
    if (!slot.empty() && !strictId(kSlots, slot, d.slot)) throw invalido("slot", slot);
    if (slot.empty()) d.slot = EquipSlot::Nenhum;
    const std::string raridade = j.value("raridade", "comum");
    if (!strictId(kRaridades, raridade, d.raridade)) throw invalido("raridade", raridade);
    const std::string mundo = j.value("mundo", "");
    if (!strictId(kMundos, mundo, d.mundo)) throw invalido("mundo", mundo);
    const bool exigeSlot = d.tipo == ItemType::Arma || d.tipo == ItemType::Armadura || d.tipo == ItemType::Implante ||
                           d.tipo == ItemType::Acessorio;
    if (exigeSlot && d.slot == EquipSlot::Nenhum) {
        throw std::runtime_error("item '" + d.id + "': tipo '" + tipo + "' precisa de slot");
    }
    if (d.slot != EquipSlot::Nenhum && d.tipo != ItemType::Tecnomagia && !exigeSlot) {
        throw std::runtime_error("item '" + d.id + "': tipo '" + tipo + "' não pode ter slot");
    }
    d.peso = std::max(0.0f, j.value("peso", 0.0f));
    d.valor = std::max(0, j.value("valor", 0));
    d.pilha = std::max(1, j.value("pilha", 1));
    if (j.contains("requisitos")) {
        const Json& r = j["requisitos"];
        d.requisitos.racas = r.value("racas", std::vector<std::string>{});
        d.requisitos.nivel = r.value("nivel", 1);
        if (r.contains("atributos")) {
            const Json& a = r["atributos"];
            d.requisitos.minimo.forca = a.value("forca", 0);
            d.requisitos.minimo.agilidade = a.value("agilidade", 0);
            d.requisitos.minimo.intelecto = a.value("intelecto", 0);
            d.requisitos.minimo.vigor = a.value("vigor", 0);
            d.requisitos.minimo.tecnologia = a.value("tecnologia", 0);
            d.requisitos.minimo.magia = a.value("magia", 0);
        }
    }
    if (j.contains("bonus")) {
        const Json& b = j["bonus"];
        d.bonus.vida = b.value("vida", 0.0f);
        d.bonus.energia = b.value("energia", 0.0f);
        d.bonus.dano = b.value("dano", 0.0f);
        d.bonus.defesa = b.value("defesa", 0.0f);
        d.bonus.velocidade = b.value("velocidade", 0.0f);
        d.bonus.critico = b.value("critico", 0.0f);
        d.bonus.regeneracao = b.value("regeneracao", 0.0f);
        if (b.contains("resistencia")) {
            const Json& r = b["resistencia"];
            d.bonus.resFisico = r.value("fisico", 0.0f);
            d.bonus.resEnergia = r.value("energia", 0.0f);
            d.bonus.resArcano = r.value("arcano", 0.0f);
        }
    }
    if (j.contains("efeito")) {
        const Json& e = j["efeito"];
        d.efeito.vida = e.value("vida", 0.0f);
        d.efeito.energia = e.value("energia", 0.0f);
        d.efeito.recarga = std::max(0.0f, e.value("recarga", kRecargaPadrao));
        d.efeito.habilidade = e.value("habilidade", std::string());
        d.efeito.antidoto = e.value("antidoto", false);
        d.efeito.som = e.value("som", std::string());
    }
    if (!d.efeito.vazio() && d.tipo != ItemType::Consumivel) {
        throw std::runtime_error("item '" + d.id + "': só consumível tem efeito");
    }
    if (d.tipo == ItemType::Consumivel && d.efeito.vazio()) {
        throw std::runtime_error("item '" + d.id + "': consumível sem efeito");
    }
    if (j.contains("cor") && j["cor"].is_array() && j["cor"].size() >= 3) {
        for (int i = 0; i < 3; ++i) d.cor[i] = static_cast<uint8_t>(j["cor"][i].get<int>());
    }
    // [armas] arma de combate e visual na mão
    d.categoria = j.value("categoria", std::string());  // [#94]
    d.armaCombate = j.value("combate", std::string());
    if (j.contains("visual")) {
        const Json& v = j["visual"];
        d.visual.item = d.id;
        d.visual.modelo = v.value("modelo", std::string());
        d.visual.mao = v.value("mao", d.visual.mao);
        d.visual.postura = v.value("postura", std::string());
        d.visual.golpe = v.value("golpe", std::string());
        d.visual.cor = d.cor;
        d.visual.raridade = static_cast<uint8_t>(d.raridade);  // [#94]
    }
    if (d.equipavel()) d.pilha = 1;  // equipamento não empilha
    if (d.chave()) d.peso = 0.0f;    // item de missão não pesa
    return d;
}

ItemRecipe parseRecipe(const Json& j) {
    ItemRecipe r;
    r.id = j.at("id").get<std::string>();
    r.nome = j.value("nome", r.id);
    for (const Json& e : j.at("entrada")) r.entradas.push_back({e.at("item").get<std::string>(), std::max(1, e.value("qtd", 1))});
    r.saida = {j.at("saida").at("item").get<std::string>(), std::max(1, j.at("saida").value("qtd", 1))};
    if (r.entradas.empty()) throw std::runtime_error("receita '" + r.id + "' sem entradas");
    return r;
}
} // namespace

bool ItemRegistry::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<ItemDef> loaded;
        for (const Json& j : root.at("itens")) {
            ItemDef d = parseItem(j);
            for (const ItemDef& o : loaded) {
                if (o.id == d.id) throw std::runtime_error("id duplicado: " + d.id);
            }
            loaded.push_back(std::move(d));
        }
        InventoryConfig cfg;
        if (root.contains("inventario")) {
            const Json& c = root["inventario"];
            cfg.capacidade = std::max(1, c.value("capacidade", cfg.capacidade));
            cfg.pesoMax = c.value("peso_max", cfg.pesoMax);
            cfg.moedaInicial = std::max(0, c.value("moeda_inicial", 0));
            cfg.raioColeta = std::max(0.3f, c.value("raio_coleta", cfg.raioColeta));  // [chao]
            cfg.duracaoChao = std::max(0.0f, c.value("duracao_chao", cfg.duracaoChao));
            cfg.fracaoVenda = std::clamp(c.value("fracao_venda", cfg.fracaoVenda), 0.0f, 1.0f);
            cfg.pesoAviso = std::clamp(c.value("peso_aviso", cfg.pesoAviso), 0.0f, 1.0f);
            cfg.pesoCritico = std::clamp(c.value("peso_critico", cfg.pesoCritico), 0.0f, 1.0f);
            if (c.contains("kit_inicial")) {
                for (const auto& [chave, valor] : c["kit_inicial"].items()) {
                    if (chave == "padrao") cfg.kitPadrao = readKit(valor);
                    else cfg.kitPorRaca.emplace_back(chave, readKit(valor));
                }
            }
        }
        itens_ = std::move(loaded);
        receitas_.clear();
        config_ = std::move(cfg);
        return finish(root, err);
    } catch (const std::exception& e) {
        if (err) *err = std::string("itens.json: ") + e.what();
        return false;
    }
}

bool ItemRegistry::appendFromJson(const Json& root, std::string* err) {
    if (!root.contains("itens") && !root.contains("receitas") && !root.contains("mundos")) return true;
    try {
        std::vector<ItemDef> extra;
        if (root.contains("itens")) {
            for (const Json& j : root["itens"]) {
                ItemDef d = parseItem(j);
                if (find(d.id)) throw std::runtime_error("itens extras: id duplicado: " + d.id);
                for (const ItemDef& o : extra) {
                    if (o.id == d.id) throw std::runtime_error("itens extras: id duplicado: " + d.id);
                }
                extra.push_back(std::move(d));
            }
        }
        for (ItemDef& d : extra) itens_.push_back(std::move(d));
        return finish(root, err);
    } catch (const std::exception& e) {
        if (err) *err = std::string("itens extras: ") + e.what();
        return false;
    }
}

bool ItemRegistry::appendFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return appendFromJson(root, err);
}

// Receitas e "mundos" do arquivo, e a conferência de que tudo o que elas citam existe.
bool ItemRegistry::finish(const Json& root, std::string* err) {
    try {
        if (root.contains("receitas")) {
            for (const Json& j : root["receitas"]) {
                ItemRecipe r = parseRecipe(j);
                if (findRecipe(r.id)) throw std::runtime_error("receita duplicada: " + r.id);
                receitas_.push_back(std::move(r));
            }
        }
        if (root.contains("mundos")) {
            for (const auto& [id, valor] : root["mundos"].items()) {
                if (id.rfind("//", 0) == 0) continue;  // comentário
                ItemDef* alvo = nullptr;
                for (ItemDef& d : itens_) {
                    if (d.id == id) alvo = &d;
                }
                if (!alvo) throw std::runtime_error("mundos: item inexistente: " + id);
                const std::string m = valor.get<std::string>();
                if (!strictId(kMundos, m, alvo->mundo)) throw std::runtime_error("item '" + id + "': mundo inválido '" + m + "'");
            }
        }
        for (const ItemRecipe& r : receitas_) {
            for (const ItemQuantity& q : r.entradas) {
                if (!find(q.id)) throw std::runtime_error("receita '" + r.id + "': item inexistente: " + q.id);
            }
            const ItemDef* saida = find(r.saida.id);
            if (!saida) throw std::runtime_error("receita '" + r.id + "': item inexistente: " + r.saida.id);
            if (saida->equipavel() && r.saida.qtd > 1) throw std::runtime_error("receita '" + r.id + "': equipamento sai um por vez");
        }
        return true;
    } catch (const std::exception& e) {
        if (err) *err = std::string("itens: ") + e.what();
        return false;
    }
}

const ItemRecipe* ItemRegistry::findRecipe(const std::string& id) const {
    for (const ItemRecipe& r : receitas_) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

std::vector<const ItemRecipe*> ItemRegistry::recipesUsing(const std::string& id) const {
    std::vector<const ItemRecipe*> out;
    for (const ItemRecipe& r : receitas_) {
        for (const ItemQuantity& q : r.entradas) {
            if (q.id == id) {
                out.push_back(&r);
                break;
            }
        }
    }
    return out;
}

std::vector<const ItemRecipe*> ItemRegistry::recipesMaking(const std::string& id) const {
    std::vector<const ItemRecipe*> out;
    for (const ItemRecipe& r : receitas_) {
        if (r.saida.id == id) out.push_back(&r);
    }
    return out;
}

const ItemDef* ItemRegistry::find(const std::string& id) const {
    for (const ItemDef& d : itens_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

} // namespace warlock
