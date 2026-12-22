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
            d.modelo = j.value("modelo", std::string());  // [roupas]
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
                d.efeito.limpaTinta = j["efeito"].value("limpar_tinta", false);  // [roupas]
                if (j["efeito"].contains("tinta") && j["efeito"]["tinta"].is_array() && j["efeito"]["tinta"].size() >= 3) {
                    d.efeito.tinge = true;
                    for (int i = 0; i < 3; ++i) d.efeito.tinta[i] = static_cast<uint8_t>(j["efeito"]["tinta"][i].get<int>());
                }
            }
            if (j.contains("cor") && j["cor"].is_array() && j["cor"].size() >= 3) {
                for (int i = 0; i < 3; ++i) d.cor[i] = static_cast<uint8_t>(j["cor"][i].get<int>());
            }
            if (j.contains("tinta_base") && j["tinta_base"].is_array() && j["tinta_base"].size() >= 3) {  // [roupas]
                d.temTintaBase = true;
                for (int i = 0; i < 3; ++i) d.tintaBase[i] = static_cast<uint8_t>(j["tinta_base"][i].get<int>());
            }
            // [armas] arma de combate e visual na mão
            d.armaCombate = j.value("combate", std::string());
            if (j.contains("visual")) {
                const Json& v = j["visual"];
                d.visual.item = d.id;
                d.visual.modelo = v.value("modelo", std::string());
                d.visual.mao = v.value("mao", d.visual.mao);
                d.visual.postura = v.value("postura", std::string());
                d.visual.golpe = v.value("golpe", std::string());
                d.visual.cor = d.cor;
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

ItemBonus itemSetBonus(const ItemSetDef& s, int vestidas) {
    ItemBonus b;
    for (const ItemSetBonus& g : s.bonus) {
        if (vestidas >= g.pecas) b += g.bonus;
    }
    return b;
}

WornPiece wornPieceFor(const ItemDef& d) {
    WornPiece w;
    w.item = d.id;
    w.modelo = d.modelo;
    w.cor = d.cor;
    if (d.temTintaBase) {
        w.tingida = true;
        w.tinta = d.tintaBase;
    }
    if (d.raridade == Rarity::Epico) w.brilho = 0.3f;
    if (d.raridade == Rarity::Lendario) {
        w.brilho = 0.35f;
        w.pulsa = true;
    }
    return w;
}

std::vector<std::string> ItemRegistry::npcSets(const std::string& raca, const std::string& mundo) const {
    for (const auto& [chave, lista] : vestesNpc_) {
        if (chave == raca + "|" + mundo) return lista;
    }
    return {};
}

Outfit ItemRegistry::npcOutfit(const std::string& raca, const std::string& mundo, size_t semente) const {
    Outfit o;
    const std::vector<std::string> lista = npcSets(raca, mundo);
    if (lista.empty()) return o;
    const ItemSetDef* cj = findSet(lista[semente % lista.size()]);
    if (!cj) return o;
    for (const std::string& id : cj->pecas) {
        const ItemDef* d = find(id);
        if (!d) continue;
        if (!d->requisitos.racas.empty() &&
            std::find(d->requisitos.racas.begin(), d->requisitos.racas.end(), raca) == d->requisitos.racas.end()) continue;
        if (d->slot == EquipSlot::Cabeca) o.cabeca = wornPieceFor(*d);
        else if (d->slot == EquipSlot::Torso) o.torso = wornPieceFor(*d);
        else if (d->slot == EquipSlot::Pernas) o.pernas = wornPieceFor(*d);
    }
    return o;
}

bool ItemRegistry::appendSetsFromJson(const Json& root, std::string* err) {
    if (!root.contains("conjuntos")) return true;
    try {
        std::vector<ItemSetDef> novos;
        for (const Json& j : root["conjuntos"]) {
            ItemSetDef s;
            s.id = j.at("id").get<std::string>();
            s.nome = j.value("nome", s.id);
            s.estilo = j.value("estilo", std::string());
            s.raca = j.value("raca", std::string());
            s.lore = j.value("lore", std::string());
            s.pecas = j.value("pecas", std::vector<std::string>{});
            for (const Json& g : j.value("bonus", Json::array())) {
                ItemSetBonus sb;
                sb.pecas = g.value("pecas", 2);
                sb.bonus.vida = g.value("vida", 0.0f);
                sb.bonus.energia = g.value("energia", 0.0f);
                sb.bonus.dano = g.value("dano", 0.0f);
                sb.bonus.defesa = g.value("defesa", 0.0f);
                sb.bonus.velocidade = g.value("velocidade", 0.0f);
                s.bonus.push_back(sb);
            }
            std::sort(s.bonus.begin(), s.bonus.end(),
                      [](const ItemSetBonus& a, const ItemSetBonus& b) { return a.pecas < b.pecas; });
            for (const std::string& p : s.pecas) {
                const ItemDef* d = find(p);
                if (!d || !d->equipavel()) {
                    if (err) *err = "conjuntos.json: '" + s.id + "' usa peça inexistente ou não equipável: " + p;
                    return false;
                }
            }
            if (findSet(s.id)) {
                if (err) *err = "conjuntos.json: id duplicado: " + s.id;
                return false;
            }
            novos.push_back(std::move(s));
        }
        if (root.contains("vestes_npc") && root["vestes_npc"].is_object()) {
            for (const auto& [raca, mundos] : root["vestes_npc"].items()) {
                for (const auto& [mundo, lista] : mundos.items()) {
                    std::vector<std::string> ids = lista.get<std::vector<std::string>>();
                    for (const std::string& id : ids) {
                        bool existe = false;
                        for (const ItemSetDef& s : novos) existe = existe || s.id == id;
                        if (!existe && !findSet(id)) {
                            if (err) *err = "conjuntos.json: vestes_npc usa conjunto inexistente: " + id;
                            return false;
                        }
                    }
                    vestesNpc_.emplace_back(raca + "|" + mundo, std::move(ids));
                }
            }
        }
        for (ItemSetDef& s : novos) {
            for (const std::string& p : s.pecas) {
                for (ItemDef& d : itens_) {
                    if (d.id == p) d.conjunto = s.id;
                }
            }
            conjuntos_.push_back(std::move(s));
        }
        return true;
    } catch (const std::exception& e) {
        if (err) *err = std::string("conjuntos.json: ") + e.what();
        return false;
    }
}

const ItemSetDef* ItemRegistry::findSet(const std::string& id) const {
    for (const ItemSetDef& s : conjuntos_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

const ItemDef* ItemRegistry::find(const std::string& id) const {
    for (const ItemDef& d : itens_) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

} // namespace warlock
