#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "entity/Entity.hpp"
#include "race/Race.hpp"

namespace warlock {

enum class ItemType { Arma, Armadura, Implante, Acessorio, Consumivel, Material };

// Onde o item vai no corpo. Nenhum = não equipável.
enum class EquipSlot { Arma, Cabeca, Torso, Pernas, Implante, Acessorio, Nenhum };
constexpr int kEquipSlots = 6;

enum class Rarity { Comum, Incomum, Raro, Epico, Lendario };

// Bônus que o item dá enquanto equipado. velocidade é fração (0.05 = +5%).
struct ItemBonus {
    float vida = 0.0f;
    float energia = 0.0f;
    float dano = 0.0f;
    float defesa = 0.0f;
    float velocidade = 0.0f;

    ItemBonus& operator+=(const ItemBonus& o);
    bool empty() const;
};

// Efeito de um consumível ao ser usado.
struct ItemEffect {
    float vida = 0.0f;
    float energia = 0.0f;
};

struct ItemRequirements {
    std::vector<std::string> racas;  // vazio = qualquer raça
    int nivel = 1;
    Attributes minimo{0, 0, 0, 0, 0, 0};
};

struct ItemDef {
    std::string id;
    std::string nome;
    std::string descricao;
    ItemType tipo = ItemType::Material;
    EquipSlot slot = EquipSlot::Nenhum;
    Rarity raridade = Rarity::Comum;
    float peso = 0.0f;  // kg
    int valor = 0;      // créditos
    int pilha = 1;      // máximo por espaço do inventário
    ItemRequirements requisitos;
    ItemBonus bonus;
    ItemEffect efeito;
    std::array<uint8_t, 3> cor{180, 200, 255};  // cor do ícone
    std::string mundo;      // [#94] vertice | eldoria | hibrido (opcional)
    std::string categoria;  // [#94] armas: espada | adaga | lanca | pesada | pistola | fuzil | escopeta | arco | cajado | punho
    std::string armaCombate;  // [armas] id em combate.json (só armas); vazio = arma da raça
    WeaponVisual visual;      // [armas] modelo na mão e clipes (só armas)

    bool equipavel() const { return slot != EquipSlot::Nenhum; }
    bool consumivel() const { return tipo == ItemType::Consumivel; }
};

struct ItemQuantity {
    std::string id;
    int qtd = 1;
};

// Configuração do inventário que vem junto de itens.json.
struct InventoryConfig {
    int capacidade = 24;   // espaços
    float pesoMax = 45.0f; // kg
    int moedaInicial = 0;
    float raioColeta = 1.6f;    // [chao] m: alcance do E para pegar item do chão
    float duracaoChao = 180.0f; // [chao] s até o item caído sumir (0 = nunca)
    std::vector<ItemQuantity> kitPadrao;
    std::vector<std::pair<std::string, std::vector<ItemQuantity>>> kitPorRaca;

    // Kit padrão + o da raça.
    std::vector<ItemQuantity> kitInicial(const std::string& racaId) const;
};

class ItemRegistry {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    // [fauna] Acrescenta os itens de `root.itens` (mesmo formato de itens.json; ids novos).
    bool appendFromJson(const Json& root, std::string* err = nullptr);

    const ItemDef* find(const std::string& id) const;
    const std::vector<ItemDef>& all() const { return itens_; }
    bool empty() const { return itens_.empty(); }
    const InventoryConfig& config() const { return config_; }

private:
    std::vector<ItemDef> itens_;
    InventoryConfig config_;
};

// Nomes para o save, os dados e a interface.
const char* itemTypeId(ItemType t);
const char* itemTypeName(ItemType t);
const char* equipSlotId(EquipSlot s);
const char* equipSlotName(EquipSlot s);
const char* rarityName(Rarity r);
EquipSlot equipSlotFromId(const std::string& id);

} // namespace warlock
