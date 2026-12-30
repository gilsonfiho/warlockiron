#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "entity/Entity.hpp"
#include "item/ItemQuantity.hpp"
#include "race/Race.hpp"

namespace warlock {

// Chave = item de missão (não se descarta, não se vende e não pesa); Tecnomagia = item híbrido
// que mistura Vértice e Eldoria (#51). Os dois novos ficam no fim: a ordem é o índice em kTipos.
enum class ItemType { Arma, Armadura, Implante, Acessorio, Consumivel, Material, Chave, Tecnomagia };

// De que mundo o item vem (filtro e tooltip). Nenhum = neutro/sem origem marcada.
enum class ItemWorld { Nenhum, Vertice, Eldoria, Hibrido };

// Onde o item vai no corpo. Nenhum = não equipável. O save guarda o id do slot (equipSlotId), não o índice.
enum class EquipSlot { Arma, Cabeca, Torso, Pernas, Implante, Acessorio, Maos, Pes, Costas, Nenhum };
constexpr int kEquipSlots = 9;
// [roupas] Slots de armadura, os que aparecem no corpo (Outfit).
constexpr std::array<EquipSlot, 6> kBodySlots{EquipSlot::Cabeca, EquipSlot::Torso, EquipSlot::Maos,
                                              EquipSlot::Pernas, EquipSlot::Pes,   EquipSlot::Costas};
// [roupas] Peça das vestes que corresponde ao slot (nullptr: slot que não aparece no corpo).
WornPiece* outfitPiece(Outfit& o, EquipSlot s);
const WornPiece* outfitPiece(const Outfit& o, EquipSlot s);

enum class Rarity { Comum, Incomum, Raro, Epico, Lendario };

// Cada atributo que um item pode alterar (ordem = ordem do tooltip).
enum class Stat { Dano, Defesa, Vida, Energia, Velocidade, Critico, Regeneracao, ResFisico, ResEnergia, ResArcano };
constexpr int kStats = 10;
const char* statName(Stat s);
bool statIsPercent(Stat s);  // fração mostrada em % (velocidade, crítico, resistências)

// Bônus que o item dá enquanto equipado. velocidade, critico e resistências são frações (0.05 = +5%);
// regeneracao é vida por segundo; resFisico/resEnergia/resArcano somam à resistência da raça.
struct ItemBonus {
    float vida = 0.0f;
    float energia = 0.0f;
    float dano = 0.0f;
    float defesa = 0.0f;
    float velocidade = 0.0f;
    float critico = 0.0f;      // chance de golpe crítico
    float regeneracao = 0.0f;  // vida/s
    float resFisico = 0.0f;
    float resEnergia = 0.0f;
    float resArcano = 0.0f;

    ItemBonus& operator+=(const ItemBonus& o);
    bool empty() const;
    float get(Stat s) const;
    void set(Stat s, float v);
};

// Efeito de um consumível ao ser usado. cura instantânea (vida/energia) e, opcionalmente,
// uma habilidade de item de habilidades.json (raca "item"): buff temporário, cura gradual,
// granada. antidoto tira marca e atordoamento. recarga = s até poder usar o mesmo item de novo.
struct ItemEffect {
    float vida = 0.0f;
    float energia = 0.0f;
    // [roupas] Tintura: pinta as peças de armadura vestidas (ou limpa a tinta).
    bool tinge = false;
    std::array<uint8_t, 3> tinta{255, 255, 255};
    bool limpaTinta = false;
    float recarga = 0.0f;
    std::string habilidade;
    bool antidoto = false;
    std::string som;  // id em audio.json (vazio = som padrão)
    bool vazio() const { return vida == 0.0f && energia == 0.0f && habilidade.empty() && !antidoto && !tinge && !limpaTinta; }
};

// Receita de criação: consome as entradas e entrega a saída.
struct ItemRecipe {
    std::string id;
    std::string nome;
    std::vector<ItemQuantity> entradas;
    ItemQuantity saida;
    int nivel = 1;  // [criacao] nível mínimo de quem cria
    bool ferreiro = false;  // [forja] só se faz com o ferreiro, na Ferraria (#182)
    int creditos = 0;       // [forja] mão de obra cobrada a cada vez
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
    ItemWorld mundo = ItemWorld::Nenhum;
    ItemRequirements requisitos;
    ItemBonus bonus;
    int espacos = 0;  // [#189] mochilas: espaços a mais no inventário enquanto vestidas
    ItemEffect efeito;
    std::array<uint8_t, 3> cor{180, 200, 255};  // cor do ícone
    std::string modelo;       // [roupas] pasta em models/outfits com o modelo 3D (vazio = o próprio id)
    bool temTintaBase = false;                    // [roupas] variante de cor do modelo compartilhado
    std::array<uint8_t, 3> tintaBase{255, 255, 255};
    std::string conjunto;     // [roupas] id do conjunto a que a peça pertence (preenchido por conjuntos.json)
    std::string categoria;  // [#94] armas: espada | adaga | lanca | pesada | pistola | fuzil | escopeta | arco | cajado | punho
    std::string armaCombate;  // [armas] id em combate.json (só armas); vazio = arma da raça
    WeaponVisual visual;      // [armas] modelo na mão e clipes (só armas)

    bool equipavel() const { return slot != EquipSlot::Nenhum; }
    bool consumivel() const { return tipo == ItemType::Consumivel; }
    bool chave() const { return tipo == ItemType::Chave; }  // item de missão
    // Item de missão não se descarta nem se vende.
    bool descartavel() const { return !chave(); }
    float pesoEfetivo() const { return chave() ? 0.0f : peso; }  // chave não pesa
};

// Configuração do inventário que vem junto de itens.json.
struct InventoryConfig {
    int capacidade = 24;   // espaços
    float pesoMax = 45.0f; // kg
    int moedaInicial = 0;
    float raioColeta = 1.6f;    // [chao] m: alcance do E para pegar item do chão
    float duracaoChao = 180.0f; // [chao] s até o item caído sumir (0 = nunca)
    float fracaoVenda = 0.5f;   // [inventario] fração do valor paga ao vender
    float pesoAviso = 0.8f;     // [inventario] acima disso a barra de peso/espaços fica amarela
    float pesoCritico = 0.95f;  // [inventario] e acima disso, vermelha
    std::vector<ItemQuantity> kitPadrao;
    // [roupas] Peças comuns que cobrem pernas e pés de saves de antes do slot de botas (formato < 3).
    std::vector<std::string> roupaSaveAntigo;
    std::vector<std::pair<std::string, std::vector<ItemQuantity>>> kitPorRaca;

    // Kit padrão + o da raça.
    std::vector<ItemQuantity> kitInicial(const std::string& racaId) const;
};

// [roupas] Conjunto de peças: bônus extras acumulados ao vestir 2, 3... peças do mesmo conjunto.
struct ItemSetBonus {
    int pecas = 2;  // vale a partir desta quantidade de peças vestidas
    ItemBonus bonus;
};
struct ItemSetDef {
    std::string id;
    std::string nome;
    std::string estilo;  // ex.: "cyberpunk" ou "arcano"
    std::string raca;    // raça de afinidade (só informativo)
    std::string lore;    // texto curto ligado a lore.json
    std::vector<std::string> pecas;  // ids de itens
    std::vector<ItemSetBonus> bonus; // em ordem crescente de peças
};
// Soma dos bônus de todos os degraus atingidos com `vestidas` peças.
ItemBonus itemSetBonus(const ItemSetDef& s, int vestidas);

// [roupas] Peça como o corpo a desenha: pasta do modelo, tinta de fábrica e brilho por raridade.
WornPiece wornPieceFor(const ItemDef& d);

class ItemRegistry {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    // Acrescenta os itens, receitas e "mundos" de `root` (mesmo formato de itens.json; ids novos).
    // "mundos": { id: "vertice|eldoria|hibrido" } marca o mundo de itens que já existem.
    bool appendFromJson(const Json& root, std::string* err = nullptr);
    // Itens extras em arquivo (fauna.json, itens_inventario.json...).
    bool appendFromFile(const std::string& path, std::string* err = nullptr);

    // [roupas] Lê "conjuntos" (conjuntos.json) e marca `conjunto` nos itens. false se aponta item inexistente.
    bool appendSetsFromJson(const Json& root, std::string* err = nullptr);
    const std::vector<ItemSetDef>& sets() const { return conjuntos_; }
    const ItemSetDef* findSet(const std::string& id) const;
    // [roupas] Conjuntos que os NPCs de uma raça vestem num mundo (vestes_npc em conjuntos.json).
    std::vector<std::string> npcSets(const std::string& raca, const std::string& mundo) const;
    // Roupa de um NPC: escolhe um conjunto da raça/mundo pelo `semente` e devolve as peças. Vazio se não há.
    Outfit npcOutfit(const std::string& raca, const std::string& mundo, size_t semente) const;

    const ItemDef* find(const std::string& id) const;
    const std::vector<ItemDef>& all() const { return itens_; }
    const std::vector<ItemRecipe>& receitas() const { return receitas_; }
    const ItemRecipe* findRecipe(const std::string& id) const;
    // Receitas que gastam `id` (para a linha "usado em" do tooltip) e que o produzem.
    std::vector<const ItemRecipe*> recipesUsing(const std::string& id) const;
    std::vector<const ItemRecipe*> recipesMaking(const std::string& id) const;
    // [criacao] O que `d` rende ao ser desmontado (receitas.json > desmontar). Vazio = não se desmonta.
    const std::vector<ItemQuantity>& salvage(const ItemDef& d) const;
    bool empty() const { return itens_.empty(); }
    const InventoryConfig& config() const { return config_; }

private:
    bool finish(const Json& root, std::string* err);  // receitas, mundos e conferência
    std::vector<ItemDef> itens_;
    std::vector<ItemSetDef> conjuntos_;
    std::vector<std::pair<std::string, std::vector<std::string>>> vestesNpc_;  // "raca|mundo" -> conjuntos
    std::vector<ItemRecipe> receitas_;
    std::array<std::array<std::vector<ItemQuantity>, 5>, 4> desmonte_;  // [criacao] [ItemWorld][Rarity]
    InventoryConfig config_;
};

// Nomes para o save, os dados e a interface.
const char* itemTypeId(ItemType t);
const char* itemTypeName(ItemType t);
const char* equipSlotId(EquipSlot s);
const char* equipSlotName(EquipSlot s);
const char* rarityName(Rarity r);
const char* itemWorldId(ItemWorld w);
const char* itemWorldName(ItemWorld w);
EquipSlot equipSlotFromId(const std::string& id);

} // namespace warlock
