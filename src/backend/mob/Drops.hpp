#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

#include "core/Random.hpp"
#include "data/Json.hpp"
#include "item/Item.hpp"

namespace warlock {

// [#95] Saque dos mobs (assets/data/drops.json).
//
// Uma tabela tem GRUPOS (materiais, consumíveis, equipamento, conjunto do chefe...).
// Cada grupo sorteia `rolagens` vezes entre as suas linhas; um grupo "por_raridade"
// primeiro sorteia a raridade (peso global em `regras.raridade`, deslocado pelo nível
// do mob) e só depois a linha dentro dela. CAMADAS (globais ou da tabela) somam ou
// trocam grupos conforme o contexto: mundo, origem do mob, distrito, nível e, nas
// fendas, o tempo que sobrou. O formato antigo (`itens`, chance por linha) continua
// valendo e é usado pelas tabelas da fauna.

// Onde e contra quem o saque está sendo sorteado.
struct DropContext {
    std::string mundo;     // nexo | eldoria (vazio = qualquer)
    std::string origem;    // arcano | tecnologico | hibrido
    std::string distrito;
    int nivel = 1;         // nível do mob (ou da fenda)
    float tempoRestante = -1.0f;  // fendas: fração (0..1) da duração que sobrou ao fechar; < 0 = não se aplica
};

struct DropLine {
    std::string item;
    float peso = 1.0f;
    int min = 1;
    int max = 1;
    int nivelMin = 0;   // só cai de mobs com nível >= isto
    int nivelMax = 0;   // 0 = sem limite
    // Preenchido por DropDatabase::bind (itens.json):
    Rarity raridade = Rarity::Comum;
    bool equipamento = false;
};

struct DropGroup {
    std::string id;
    float chance = 1.0f;      // chance de o grupo rolar
    int rolagensMin = 1;
    int rolagensMax = 1;
    bool porRaridade = false; // sorteia a raridade antes da linha (e recebe o pity)
    bool garantido = false;   // chefe: o grupo sempre rola (chance ignorada)
    float impulso = 1.0f;     // multiplica o peso das raridades acima de comum
    std::vector<DropLine> linhas;
};

struct DropCondition {
    std::vector<std::string> mundos, origens, distritos;
    int nivelMin = 0;
    int nivelMax = 0;
    float tempoRestanteMin = -1.0f;  // fendas: fechou com pelo menos esta fração do tempo sobrando
    bool matches(const DropContext& c) const;
};

struct DropLayer {
    std::string id;
    DropCondition quando;
    bool substitui = false;  // true: troca o grupo de mesmo id em vez de somar
    std::vector<DropGroup> grupos;
};

// Formato antigo: cada linha rola a própria chance.
struct DropEntry {
    std::string item;
    float chance = 1.0f;
    int min = 1;
    int max = 1;
};

struct DropTable {
    std::string id;
    std::string herda;               // tabela-base (grupos e camadas dela entram primeiro)
    bool chefe = false;              // pode soltar mais de um equipamento
    int maxEquipamento = 1;          // equipamentos por abate (chefe pode mais)
    bool semCamadasGlobais = false;
    std::vector<DropEntry> itens;    // formato antigo
    std::vector<DropGroup> grupos;
    std::vector<DropLayer> camadas;
};

// Um item sorteado (id em itens.json).
struct DropRoll {
    std::string item;
    int quantidade = 0;
};

// Regras globais: peso por raridade, escala com o nível, pity e feedback do item no chão.
struct DropPityTier {
    Rarity raridade = Rarity::Raro;
    int inicio = 10;     // a chance do raro começa a subir depois de tantos abates sem ele
    int garantia = 25;   // no abate seguinte a este o raro é garantido
};

struct DropFeedback {
    float duracaoMult = 1.0f;  // x duracao_chao: item raro fica mais tempo
    float coluna = 1.8f;       // m: altura da coluna de luz
    int aneis = 3;
    float brilho = 0.12f;      // opacidade do halo
    float pulso = 3.0f;        // rad/s
    std::string som = "saque"; // efeito em audio.json
    bool destaque = false;     // aviso de abate em destaque
};

struct DropRules {
    std::array<float, 5> pesoRaridade{60.0f, 28.0f, 9.0f, 2.5f, 0.5f};
    std::array<float, 5> pesoPorNivel{-2.0f, 0.3f, 0.8f, 0.35f, 0.08f};
    float quantidadePorNivel = 0.06f;  // +6% de quantidade por nível acima do 1
    std::vector<DropPityTier> pity;
    float prioridadeDono = 15.0f;      // s em que só quem matou pega o item
    std::array<DropFeedback, 5> feedback;

    DropRules();  // feedback padrão por raridade (drops.json sobrescreve)
};

// Contadores de abates sem raro, por faixa de raridade ("raro", "epico"). Vão no save
// em extra["drops"]; save antigo sem o bloco começa em zero.
class DropPity {
public:
    int get(Rarity r) const;
    void set(Rarity r, int v);
    void clear() { contadores_.clear(); }
    Json toJson() const;
    void fromJson(const Json& j);

private:
    std::map<std::string, int> contadores_;
};

class DropDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // [fauna] Acrescenta as tabelas de `root.tabelas` (mesmo formato de drops.json; ids novos).
    bool appendFromJson(const Json& root, std::string* err = nullptr);

    // Resolve raridade e tipo de cada linha pelos itens e confere que todo id existe.
    // false + err se algum item não existir ou um não-chefe tiver mais de um equipamento.
    bool bind(const ItemRegistry& itens, std::string* err = nullptr);

    const DropTable* find(const std::string& id) const;
    const std::vector<DropTable>& all() const { return tabelas_; }
    const DropRules& regras() const { return regras_; }
    const std::vector<DropLayer>& camadasGlobais() const { return camadas_; }

    // Compatível com o formato antigo: contexto vazio, nível 1, sem pity.
    std::vector<DropRoll> roll(const std::string& tabela, Random& rng) const;
    // Saque completo. `pity` (opcional) é o contador do jogador que matou.
    std::vector<DropRoll> roll(const std::string& tabela, const DropContext& ctx, Random& rng,
                               DropPity* pity = nullptr) const;

    // Todos os itens que a tabela pode soltar para um mob dessa origem (glossário).
    std::vector<std::string> possibleItems(const std::string& tabela, const std::string& origem = "") const;
    // Grupos efetivos para o contexto (base + camadas), já resolvidos. Usado pelo roll e pelos testes.
    std::vector<DropGroup> resolve(const DropTable& t, const DropContext& ctx) const;
    // Peso de cada raridade para um mob desse nível (já com `impulso`).
    std::array<float, 5> pesosRaridade(int nivel, float impulso = 1.0f) const;

private:
    bool parseTables(const Json& root, std::vector<DropTable>& out, std::string* err) const;

    std::vector<DropTable> tabelas_;
    std::vector<DropLayer> camadas_;
    DropRules regras_;
};

} // namespace warlock
