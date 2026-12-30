#pragma once

#include "combat/CombatDefs.hpp"
#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "item/Inventory.hpp"
#include "item/ItemView.hpp"
#include "race/Race.hpp"
#include "raylib.h"
#include "ui/CharacterPreview.hpp"
#include "ui/ItemIcons.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Tela de inventário (tecla I): equipamento e o personagem vestido em 3D à esquerda (arrastar gira; o item sob o
// cursor aparece no corpo antes de equipar); à direita, abas de categoria (1-7) e de receitas (8),
// busca, ordenação e a mochila em grade com miniaturas 3D; barras de peso e de espaços; tooltip que compara
// com o equipado. A tela só pede ações; quem altera o inventário é o Game.
// Mouse: passar por cima seleciona, clique equipa/usa/desequipa, arrastar move/equipa, Shift+clique divide a
// pilha. Teclado: setas/WASD navegam, Tab troca mochila/equipamento, Enter/E age, X descarta (Shift+X a pilha
// toda), F favorita, O organiza, / busca, 1-8 abas, G glossário, C mostra as receitas do item e Z o desmonta.
// Receitas: lista à esquerda (rolagem) e, à direita, o que o item faz, os ingredientes e o botão Criar;
// T troca a categoria, R mostra só as possíveis, Enter cria uma e Shift+Enter todas as que der.
class InventoryScreen {
public:
    struct Context {
        const Inventory* inv = nullptr;
        const RaceRegistry* racas = nullptr;
        EquipContext quem;
        std::string nomeJogador;
        const CombatDefs* combate = nullptr;  // [#94] números da arma no tooltip e comparação com a equipada
        const AbilityDatabase* habilidades = nullptr;  // descreve buffs e granadas dos consumíveis
        ItemIcons* icons = nullptr;                    // miniaturas 3D (opcional)
        CharacterRenderer* personagens = nullptr;      // [roupas] corpo da prévia (opcional)
        CharacterPreview* previa = nullptr;            // [roupas] textura da prévia (opcional)
    };

    struct Action {
        enum class Tipo { Nenhuma, Fechar, Usar, Equipar, Desequipar, Descartar, Glossario, Mover, Dividir, Favoritar, Organizar, Criar, Desmontar };
        Tipo tipo = Tipo::Nenhuma;
        int espaco = -1;                     // mochila
        EquipSlot slot = EquipSlot::Nenhum;  // equipamento
        int destino = -1;                    // Mover/Dividir/Desequipar: espaço de destino
        int qtd = 1;                         // Descartar/Dividir/Criar (Criar: 0 = quantas os materiais derem)
        std::string id;                      // Favoritar (item) e Criar (receita)
    };

    void enter();
    // [forja] Abre na aba Receitas pelas mãos do ferreiro (#182): libera as receitas só dele e as põe na frente.
    void enterForge(const std::string& raca);
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    // Mensagem curta no rodapé (ok = verde; senão vermelho).
    void notify(const std::string& msg, bool ok);
    // Esc: fecha a confirmação, o divisor de pilha ou a busca. true = consumiu o Esc (a tela não fecha).
    bool escape();

    // Estado da apresentação (testes e prints).
    ViewQuery& query() { return query_; }
    void setTab(int aba);  // 0..6 = Categoria, 7 = Receitas
    void setSearch(const std::string& t);  // busca da aba atual (a de receitas é separada)

private:
    static constexpr int kColunas = 7;
    static constexpr int kAbas = kCategorias + 1;
    static constexpr int kLinhasReceita = 9;  // [criacao] receitas à vista na lista
    enum class Modal { Nenhum, Descartar, Dividir, Desmontar };

    struct Layout {
        Rectangle painel{};
        std::vector<Rectangle> celulas;  // uma por espaço exibido
        std::vector<Rectangle> receitas;  // linhas visíveis da lista
        Rectangle detalhe{};              // [criacao] receita escolhida
        Rectangle criar{};
        Rectangle abas[kAbas]{};
        Rectangle busca{};
        Rectangle ordem{};
        Rectangle organizar{};
        Rectangle equip[kEquipSlots]{};
        Rectangle previa{};  // [roupas]
        Rectangle peso{};
        Rectangle espacos{};
        Rectangle abaGlossario{};  // [glossario]
        Rectangle modal{};
        Rectangle modalOk{};
        Rectangle modalCancela{};
        Rectangle modalMenos{};
        Rectangle modalMais{};
        float s = 1.0f;
    };
    Layout layout(int nCelulas, int nReceitas) const;
    // Espaços da mochila na ordem em que aparecem na grade (todos, na vista normal; só os que passam
    // no filtro, nas outras).
    std::vector<int> celulas(const Inventory& inv) const;
    int posicaoDe(const std::vector<int>& cels, int espaco) const;
    Action actionFor(const Context& c) const;
    Action tentaDescartar(const Context& c, int espaco, int qtd);
    void drawTooltip(const Fonts& fonts, const Context& c, const ItemDef& d, int qtd, Rectangle ancora,
                     bool equipado) const;
    void drawCelula(const Fonts& fonts, const Context& c, Rectangle r, int espaco, bool foco, bool alvoDrop, float a) const;
    void drawIcone(const Context& c, const ItemDef& d, Rectangle r, float a, const std::array<uint8_t, 3>* tintura = nullptr) const;
    // [roupas] O que a prévia veste: o equipado, mais a peça (ou a tintura) em foco. `provando` = item em prova.
    Outfit previewOutfit(const Context& c, const ItemDef** provando) const;
    void drawPrevia(const Fonts& fonts, const Context& c, Rectangle r, float a) const;
    std::string& busca() { return aba_ == kCategorias ? qReceita_.busca : query_.busca; }
    const std::string& busca() const { return aba_ == kCategorias ? qReceita_.busca : query_.busca; }
    Action updateReceitas(const Context& c, const Layout& l, const std::vector<int>& lista, bool clicou, const UiSounds* sons);
    void drawReceitas(const Fonts& fonts, const Context& c, const Layout& l, float dy, float a) const;
    void drawDetalheReceita(const Fonts& fonts, const Context& c, const ItemRecipe& r, Rectangle d, Rectangle botao, float a) const;
    void drawModal(const Fonts& fonts, const Context& c, const Layout& l, float a) const;
    void typeSearch();

    float tempo_ = 0.0f;
    bool focoEquip_ = false;
    int sel_ = 0;       // espaço da mochila escolhido (fica guardado mesmo que o filtro o esconda)
    int selEquip_ = 0;  // slot de equipamento em foco
    int aba_ = 0;       // 0..6 categorias, 7 receitas
    int selReceita_ = 0;    // índice em ItemRegistry::receitas()
    int topoReceita_ = 0;   // primeira linha visível da lista filtrada
    RecipeQuery qReceita_;  // [criacao]
    ViewQuery query_;
    bool buscando_ = false;
    Modal modal_ = Modal::Nenhum;
    int modalEspaco_ = -1;
    int modalQtd_ = 1;
    float aviso_ = 0.0f;
    bool avisoOk_ = true;
    std::string avisoTexto_;
    Vector2 ultimoMouse_{};
    bool mostrarTooltip_ = true;
    // Arrastar e soltar: origem (espaço da mochila ou slot de equipamento) e ponto onde o botão desceu.
    int arrasta_ = -1;
    int arrastaEquip_ = -1;
    Vector2 arrastaDe_{};
    bool arrastando_ = false;
    bool desceuNaCelula_ = false;
    float previaYaw_ = 0.35f;  // [roupas] giro do personagem (rad)
    bool girando_ = false;
};

// Ícone vetorial do item (arma, armadura, consumível...) dentro de `r`. Reserva dos itens sem modelo 3D.
void drawItemIcon(const ItemDef& d, Rectangle r, float alpha = 1.0f);
Color rarityColor(Rarity r);
// Dano por segundo da arma (com o bônus dela), sem combos nem efeitos.
float weaponDps(const CombatDefs& cd, const ItemDef& d);
// Símbolo da raridade (forma, não só cor): círculo, losango, triângulo, hexágono e estrela.
void drawRaritySymbol(Rarity r, Vector2 centro, float raio, Color c);

} // namespace warlock::fe::ui
