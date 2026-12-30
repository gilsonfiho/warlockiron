#pragma once

#include <array>
#include <map>
#include <set>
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

// Por que descartar/vender foi recusado.
enum class DiscardResult { Ok, Vazio, Missao, Favorito };
const char* describe(DiscardResult r);

enum class CraftResult { Ok, SemMateriais, SemEspaco, NivelInsuficiente, Favorito, NaoDesmonta, SoNoFerreiro, SemCreditos };
const char* describe(CraftResult r);

// Verifica só os requisitos do item (sem olhar o inventário).
EquipResult checkRequirements(const ItemDef& d, const EquipContext& ctx);

// Inventário do jogador: espaços com pilhas, limite de peso, equipamento por
// slot do corpo e créditos. Lógica pura: o frontend só desenha e pede ações.
class Inventory {
public:
    static constexpr int kFormato = 3;  // versão do bloco "inventario" no save (1 = sem favoritos; 2 = sem mãos, pés e costas)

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

    // Descarta (some do jogo). Item de missão e favorito não saem.
    DiscardResult canDiscard(int slot) const;
    int discard(int slot, int qtd = 1, DiscardResult* motivo = nullptr);
    // Vende ao preço de valor * fracao_venda; item de missão e favorito não se vendem. Devolve os créditos.
    DiscardResult canSell(int slot) const;
    int sellValue(int slot, int qtd = 1) const;
    int sell(int slot, int qtd = 1, DiscardResult* motivo = nullptr);

    // Favoritos (por id de item) travam o descarte e a venda. Vão no save.
    bool isFavorite(const std::string& id) const { return favoritos_.count(id) > 0; }
    void setFavorite(const std::string& id, bool fav);
    bool toggleFavorite(const std::string& id);  // devolve o novo estado
    const std::set<std::string>& favorites() const { return favoritos_; }

    // Arrastar e soltar: move a pilha para `para`; vazio = muda de lugar, mesmo item = junta
    // (o que não couber fica), outro item = troca de lugar.
    bool moveSlot(int de, int para);
    // Divide a pilha: manda `qtd` para o espaço `para` (vazio) ou, com -1, para o primeiro vazio.
    // Devolve o espaço de destino ou -1.
    int splitStack(int de, int qtd, int para = -1);
    // Junta pilhas do mesmo item e ordena (tipo, raridade, nome); favoritos primeiro dentro do grupo.
    void organize();
    // Ordem de chegada do item (maior = mais recente). Não vai no save.
    uint32_t acquired(const std::string& id) const;

    // Criação: gasta as entradas e entrega a saída (só se couber). Equipamento marcado como favorito não é
    // gasto. `nivel` é o do personagem, comparado com o mínimo da receita. `forja` = o ferreiro está
    // fazendo: sem ele, receita de ferreiro é recusada.
    // A mão de obra (ItemRecipe::creditos) sai junto com os materiais.
    static constexpr int kQualquerNivel = 1 << 20;
    // Pode criar agora? Olha ferreiro, nível, materiais, favoritos e créditos (o espaço só craft() confere).
    CraftResult checkCraft(const ItemRecipe& r, int nivel = kQualquerNivel, bool forja = false) const;
    bool canCraft(const ItemRecipe& r, int nivel = kQualquerNivel, bool forja = false) const { return checkCraft(r, nivel, forja) == CraftResult::Ok; }
    int craftableTimes(const ItemRecipe& r) const;  // quantas vezes os materiais (e os créditos) dão
    CraftResult craft(const ItemRecipe& r, int nivel = kQualquerNivel, bool forja = false);
    // Desmontar: troca um equipamento da mochila pelos materiais de ItemRegistry::salvage (só se couberem todos).
    // Item favorito e item que não rende nada são recusados.
    CraftResult canSalvage(int slot) const;
    CraftResult salvage(int slot);

    // Recarga entre usos de consumíveis (s). tick() é chamado a cada quadro.
    float cooldown(const std::string& id) const;
    void tick(float dt);

    // Equipa o item do espaço `slot`; o que estava equipado volta para a mochila.
    EquipResult equip(int slot, const EquipContext& ctx);
    // Devolve o item equipado para a mochila (para o espaço `destino`, se vazio). false se não havia item ou não coube
    // (tirar uma mochila também exige que o conteúdo caiba sem os espaços dela).
    bool unequip(EquipSlot s, int destino = -1);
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

    // Usa um consumível do espaço `slot` (gasta 1 e inicia a recarga do efeito). false se não for
    // consumível ou se ainda estiver em recarga (veja cooldown()).
    bool use(int slot, ItemEffect* efeito);

    int moeda() const { return moeda_; }
    void earn(int creditos);
    bool spend(int creditos);  // false (e nada muda) se não houver saldo

    // Créditos de itens.json e o kit inicial da classe (#147); sem classe ou sem kit nela, o da raça em itens.json.
    void giveStarterKit(const std::string& racaId, const ClassDef* classe = nullptr);
    // Veste o que está na mochila nos slots vazios (personagem novo e prévia da criação).
    void equiparVazios(const EquipContext& ctx);

    Json toJson() const;
    // Lê o bloco do save. Itens que não existem mais em itens.json são ignorados.
    bool fromJson(const Json& j, std::string* err = nullptr);

private:
    // [#189] Capacidade = base + espaços das mochilas vestidas. Ao diminuir, leva o que sobraria fora para
    // espaços vazios; false (e nada muda) se não couber.
    bool ajustarCapacidade();
    const ItemDef* def(const std::string& id) const;
    float unitWeight(const std::string& id) const;
    int stackLimit(const std::string& id) const;

    const ItemRegistry* itens_ = nullptr;
    std::vector<ItemStack> espacos_;
    int capacidadeBase_ = 0;  // [#189] sem mochila
    std::array<ItemStack, kEquipSlots> equipado_{};
    std::array<std::pair<bool, std::array<uint8_t, 3>>, kEquipSlots> tinta_{};  // [roupas]
    std::set<std::string> favoritos_;
    std::map<std::string, uint32_t> chegada_;
    std::map<std::string, float> recargas_;
    uint32_t contador_ = 0;
    float pesoMax_ = 45.0f;
    int moeda_ = 0;
};

} // namespace warlock
