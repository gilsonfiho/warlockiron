#include "item/Item.hpp"

#include <algorithm>

namespace warlock {

namespace {
struct Nome {
    const char* id;
    const char* nome;
};

constexpr Nome kTipos[] = {
    {"arma", "Arma"},           {"armadura", "Armadura"},     {"implante", "Implante"},
    {"acessorio", "Acessório"}, {"consumivel", "Consumível"}, {"material", "Material"},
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

std::vector<ItemQuantity> readKit(const Json& arr) {
    std::vector<ItemQuantity> kit;
    if (!arr.is_array()) return kit;
    for (const Json& k : arr) kit.push_back({k.at("item").get<std::string>(), k.value("qtd", 1)});
    return kit;
}
} // namespace

ItemBonus& ItemBonus::operator+=(const ItemBonus& o) {
    vida += o.vida;
    energia += o.energia;
    dano += o.dano;
    defesa += o.defesa;
    velocidade += o.velocidade;
    return *this;
}

bool ItemBonus::empty() const {
    return vida == 0.0f && energia == 0.0f && dano == 0.0f && defesa == 0.0f && velocidade == 0.0f;
}

const char* itemTypeId(ItemType t) { return kTipos[static_cast<int>(t)].id; }
const char* itemTypeName(ItemType t) { return kTipos[static_cast<int>(t)].nome; }
const char* equipSlotId(EquipSlot s) { return kSlots[static_cast<int>(s)].id; }
const char* equipSlotName(EquipSlot s) { return kSlots[static_cast<int>(s)].nome; }
const char* rarityName(Rarity r) { return kRaridades[static_cast<int>(r)].nome; }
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

bool ItemRegistry::loadFromJson(const Json& root, std::string* err) {
    try {
        std::vector<ItemDef> loaded;
        for (const Json& j : root.at("itens")) {
            ItemDef d;
            d.id = j.at("id").get<std::string>();
            d.nome = j.value("nome", d.id);
            d.descricao = j.value("descricao", "");
            d.tipo = fromId(kTipos, j.value("tipo", "material"), ItemType::Material);
            d.slot = equipSlotFromId(j.value("slot", ""));
            d.raridade = fromId(kRaridades, j.value("raridade", "comum"), Rarity::Comum);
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
            }
            if (j.contains("efeito")) {
                d.efeito.vida = j["efeito"].value("vida", 0.0f);
                d.efeito.energia = j["efeito"].value("energia", 0.0f);
            }
            if (j.contains("cor") && j["cor"].is_array() && j["cor"].size() >= 3) {
                for (int i = 0; i < 3; ++i) d.cor[i] = static_cast<uint8_t>(j["cor"][i].get<int>());
            }
            // [armas] arma de combate e visual na mão
            d.mundo = j.value("mundo", std::string());
            d.categoria = j.value("categoria", std::string());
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
            if (c.contains("kit_inicial")) {
                for (const auto& [chave, valor] : c["kit_inicial"].items()) {
                    if (chave == "padrao") cfg.kitPadrao = readKit(valor);
                    else cfg.kitPorRaca.emplace_back(chave, readKit(valor));
                }
            }
        }
        itens_ = std::move(loaded);
        config_ = std::move(cfg);
        return true;
    } catch (const std::exception& e) {
        if (err) *err = std::string("itens.json: ") + e.what();
        return false;
    }
}

bool ItemRegistry::appendFromJson(const Json& root, std::string* err) {
    if (!root.contains("itens")) return true;
    ItemRegistry extra;
    if (!extra.loadFromJson(root, err)) return false;
    for (const ItemDef& d : extra.itens_) {
        if (find(d.id)) {
            if (err) *err = "itens extras: id duplicado: " + d.id;
            return false;
        }
    }
    for (ItemDef& d : extra.itens_) itens_.push_back(std::move(d));
    return true;
}

const ItemDef* ItemRegistry::find(const std::string& id) const {
    for (const ItemDef& d : itens_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

} // namespace warlock
