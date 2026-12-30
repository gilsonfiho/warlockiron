#pragma once

#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "item/Inventory.hpp"

namespace warlock {

// Lógica da apresentação do inventário sem janela: abas, busca, ordenação, seleção e a
// comparação do tooltip com o item equipado. O frontend só desenha o que sai daqui.

// Abas de categoria. Implantes reúne implantes, acessórios e tecnomagia; Missão = itens-chave.
enum class Categoria { Tudo, Armas, Armaduras, Implantes, Consumiveis, Materiais, Missao };
constexpr int kCategorias = 7;
const char* categoriaNome(Categoria c);
bool inCategory(const ItemDef& d, Categoria c);

enum class Ordem { Espaco, Raridade, Tipo, Peso, Valor, Recentes };
constexpr int kOrdens = 6;
const char* ordemNome(Ordem o);

struct ViewQuery {
    Categoria categoria = Categoria::Tudo;
    std::string busca;  // trecho do nome, sem diferenciar maiúsculas e acentos
    Ordem ordem = Ordem::Espaco;
    bool decrescente = false;  // Raridade/Peso/Valor/Recentes começam do maior; isto inverte

    // Mostra a mochila como ela é (com espaços vazios para arrastar).
    bool identidade() const { return categoria == Categoria::Tudo && busca.empty() && ordem == Ordem::Espaco; }
};

// Espaços (índices da mochila) que passam na consulta, na ordem pedida. Só espaços ocupados.
std::vector<int> filterSlots(const Inventory& inv, const ViewQuery& q);
// Quantos espaços ocupados cada aba tem (a busca vale, a aba não).
int categoryCount(const Inventory& inv, Categoria c, const std::string& busca = {});

// `preferido` é o espaço que o jogador escolheu. Se ele sumiu da lista filtrada, devolve o vizinho
// mais próximo que continua visível (ou -1 se a lista está vazia); quando a lista volta a
// incluí-lo, o chamador passa o mesmo `preferido` e a seleção volta ao lugar.
int resolveSelection(const std::vector<int>& visiveis, int preferido);

// Minúsculas e sem acento (UTF-8 do português), para a busca.
std::string foldText(const std::string& s);

// Linha da comparação do tooltip.
struct StatDelta {
    Stat stat = Stat::Dano;
    float novo = 0.0f;    // valor do item que se olha
    float atual = 0.0f;   // valor do item equipado no mesmo slot (0 se não há)
    float delta = 0.0f;   // novo - atual
};
// Diferença por atributo entre `novo` e o que está equipado (`atual` nulo = slot vazio). Só traz
// atributos em que um dos dois tem valor. Atributos de dano/defesa/etc. sobem = bom.
std::vector<StatDelta> compareBonus(const ItemBonus& novo, const ItemBonus* atual);
// Item do mesmo slot que `d` ocuparia, ou nullptr (item não equipável, ou slot vazio).
const ItemDef* equippedFor(const Inventory& inv, const ItemDef& d);
// Texto "+3" / "-2" / "+5%" / "+0.5/s".
std::string formatStat(Stat s, float valor, bool comSinal);

// O que o item ajuda a criar (nomes, sem repetir). `max` > 0 corta a lista e termina em "e mais N".
std::string usedInText(const ItemRegistry& reg, const ItemDef& d, int max = 0);
// [criacao] "2x Fio de Cobre, 1x Circuito Queimado".
std::string quantitiesText(const ItemRegistry& reg, const std::vector<ItemQuantity>& itens);
// [criacao] O que o item faz, uma frase por linha: bônus de quem equipa e efeitos de quem usa. Material
// devolve vazio (a função dele é a de usedInText); os números da arma vêm de combate.json, na tela.
std::vector<std::string> functionLines(const ItemDef& d, const AbilityDatabase* habilidades);

// [criacao] Filtro da aba Receitas. A categoria é a do item criado; a busca vale para o nome do item criado e
// dos ingredientes, então procurar um material mostra tudo o que ele ajuda a fazer.
struct RecipeQuery {
    Categoria categoria = Categoria::Tudo;
    std::string busca;
    bool soPossiveis = false;  // só as que dá para criar agora
    bool forja = false;        // [forja] no ferreiro (#182): as receitas dele vêm primeiro
    std::string raca;          // [forja] peças que esta raça não veste vão para o fim
};
// Índices de ItemRegistry::receitas() que passam na consulta, na ordem dos dados (na forja: as do ferreiro que o
// jogador pode vestir, as comuns e, por fim, as de outras raças).
std::vector<int> filterRecipes(const Inventory& inv, const RecipeQuery& q, int nivel);

// Estado da barra de peso ou de espaços: 0 normal, 1 aviso (> 80%), 2 crítico (> 95%).
int loadLevel(float fracao, const InventoryConfig& cfg);

} // namespace warlock
