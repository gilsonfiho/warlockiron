#pragma once

#include <array>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "item/Item.hpp"

namespace warlock {

struct ItemStack {
    std::string id;
    int qtd = 0;
    bool empty() const { return qtd <= 0 || id.empty(); }
};

// Quem tenta equipar: raça, atributos e nível decidem os requisitos.
struct EquipContext {
    std::string racaId;
    Attributes atributos;
    int nivel = 1;
};

enum class EquipResult {
    Ok,
    EspacoVazio,
    NaoEquipavel,
    RacaIncompativel,
    NivelInsuficiente,
    AtributoInsuficiente,
    SemEspaco,
};
const char* describe(EquipResult r);

// Verifica só os requisitos do item (sem olhar o inventário).
EquipResult checkRequirements(const ItemDef& d, const EquipContext& ctx);

// Inventário do jogador: espaços com pilhas, limite de peso, equipamento por
// slot do corpo e créditos. Lógica pura: o frontend só desenha e pede ações.
class Inventory {
public:
    static constexpr int kFormato = 1;  // versão do bloco "inventario" no save

    Inventory() = default;
    Inventory(const ItemRegistry* itens, int capacidade, float pesoMax);
    // Inventário vazio com a configuração de itens.json.
    explicit Inventory(const ItemRegistry* itens);

    const ItemRegistry* registry() const { return itens_; }
    int capacidade() const { return static_cast<int>(espacos_.size()); }
    float pesoMax() const { return pesoMax_; }
    float peso() const;  // itens na mochila + equipados
    const std::vector<ItemStack>& slots() const { return espacos_; }
    const ItemStack& slot(int i) const;
    int freeSlots() const;
    void clear();

    // Adiciona até `qtd`, completando pilhas antes de ocupar espaços novos.
    // Devolve quanto coube (pode ser parcial por falta de espaço ou de peso).
    int add(const std::string& id, int qtd = 1);
    // Quanto de `id` ainda caberia.
    int roomFor(const std::string& id) const;
    // Remove até `qtd` de qualquer espaço (das pilhas do fim primeiro). Devolve quanto saiu.
    int remove(const std::string& id, int qtd = 1);
    int removeAt(int slot, int qtd = 1);
    int count(const std::string& id) const;  // só a mochila
    bool has(const std::string& id, int qtd = 1) const { return count(id) >= qtd; }

    // Equipa o item do espaço `slot`; o que estava equipado volta para a mochila.
    EquipResult equip(int slot, const EquipContext& ctx);
    // Devolve o item equipado para a mochila. false se não havia item ou não coube.
    bool unequip(EquipSlot s);
    const ItemStack& equipped(EquipSlot s) const { return equipado_[static_cast<size_t>(s)]; }
    ItemBonus bonus() const;  // soma dos bônus de tudo que está equipado + bônus de conjunto
    // [roupas] Quantas peças do conjunto estão vestidas e o bônus extra que isso dá.
    int setCount(const std::string& conjunto) const;
    ItemBonus setBonus() const;
    // [roupas] Tinta da peça vestida no slot (cabeça, torso ou pernas); vazia = cor de fábrica.
    bool dyed(EquipSlot s) const { return tinta_[static_cast<size_t>(s)].first; }
    std::array<uint8_t, 3> dyeColor(EquipSlot s) const { return tinta_[static_cast<size_t>(s)].second; }
    // Pinta todas as peças de armadura vestidas. false se não há nenhuma.
    bool dye(const std::array<uint8_t, 3>& cor);
    bool clearDye();
    // [roupas] O que está vestido em cabeça, torso e pernas (id e cor do item).
    Outfit outfit() const;

    // Usa um consumível do espaço `slot` (gasta 1). false se não for consumível.
    bool use(int slot, ItemEffect* efeito);

    int moeda() const { return moeda_; }
    void earn(int creditos);
    bool spend(int creditos);  // false (e nada muda) se não houver saldo

    // Kit inicial e créditos de itens.json.
    void giveStarterKit(const std::string& racaId);

    Json toJson() const;
    // Lê o bloco do save. Itens que não existem mais em itens.json são ignorados.
    bool fromJson(const Json& j, std::string* err = nullptr);

private:
    const ItemDef* def(const std::string& id) const;
    float unitWeight(const std::string& id) const;
    int stackLimit(const std::string& id) const;

    const ItemRegistry* itens_ = nullptr;
    std::vector<ItemStack> espacos_;
    std::array<ItemStack, kEquipSlots> equipado_{};
    std::array<std::pair<bool, std::array<uint8_t, 3>>, kEquipSlots> tinta_{};  // [roupas]
    float pesoMax_ = 45.0f;
    int moeda_ = 0;
};

} // namespace warlock
