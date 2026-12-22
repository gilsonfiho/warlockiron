#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "mob/Mob.hpp"

namespace warlock {

// [fauna] Animais místicos de Eldoria (issue #84). Cada espécie é um MobDef
// (modelo, vida, drops, XP: o mesmo caminho dos mobs) mais um bloco "fauna" com o
// que é só do bicho: como reage ao jogador, onde vive, sob que lua aparece e se
// dá para domar. Tudo vem de assets/data/fauna.json.

enum class FaunaBehavior {
    Pacifico,     // pasta, vigia e foge; nunca revida
    Neutro,       // ignora o jogador, mas revida (e persegue) se for atacado
    Territorial,  // defende o ninho: avisa e ataca quem entra no território
    Hostil,       // ataca o jogador assim que o percebe
};

const char* faunaBehaviorName(FaunaBehavior b);   // id em JSON: pacifico | neutro | territorial | hostil
const char* faunaBehaviorLabel(FaunaBehavior b);  // para a tela ("Pacífico", ...)
bool parseFaunaBehavior(const std::string& s, FaunaBehavior& out);

// Onde a espécie vive: um distrito do mundo, com limite e respawn próprios.
struct FaunaHabitat {
    std::string distrito;
    std::string mundo = "eldoria";
    int max = 3;                     // vivos ao mesmo tempo neste habitat (contando corpos)
    float respawn = 45.0f;           // s entre a vaga abrir e o próximo nascer
    int bandoMin = 1;                // quantos nascem juntos (manada)
    int bandoMax = 1;
    float distanciaMinJogador = -1;  // m; < 0 = regra geral
};

// Doma: aproximar-se devagar com a isca na mochila e ficar perto e calmo até a
// criatura confiar. Libera a montaria `montaria` (montarias.json, "exige_doma").
struct FaunaTaming {
    bool ativa = false;
    std::string montaria;            // id em montarias.json
    std::string isca;                // item (itens.json) consumido ao domar
    int iscaQtd = 1;
    int nivelMin = 1;                // nível do jogador
    float tempo = 6.0f;              // s de calma até a criatura confiar
    float alcance = 3.6f;            // m do jogador até a borda do bicho
    float velocidadeMax = 1.9f;      // m/s: acima disso o jogador assusta
    float tolerancia = 2.5f;         // s fora das condições antes de a doma falhar
    float recuo = 0.5f;              // progresso (fração/s) que se perde fora das condições
    float fugaComIsca = 5.0f;        // m: raio de fuga com isca e passo lento
    float recarga = 25.0f;           // s sem aceitar doma depois de um susto
    std::string fraseInicio;         // balão ao começar
    std::string fraseSucesso;
    std::string fraseFalha;
};

// Parte "fauna" de uma espécie (a parte de mob fica no MobDef de mesmo id).
struct FaunaSpec {
    std::string id;                  // = MobDef::id
    FaunaBehavior comportamento = FaunaBehavior::Pacifico;
    std::vector<FaunaHabitat> habitats;
    std::vector<std::string> luas;   // ids das luas sob as quais aparece; vazio = sempre
    float alerta = 16.0f;            // m: percebe o jogador e para de pastar
    float fuga = 10.0f;              // m: foge (pacífico)
    float fugaCorrida = 1.5f;        // multiplicador do raio de fuga se o jogador corre
    float fugaFim = 1.8f;            // para de fugir a fuga * isto
    float territorio = 0.0f;         // m em volta do ninho (territorial)
    float aviso = 1.6f;              // s de rosnado antes de atacar (territorial)
    float perseguir = 28.0f;         // m: desiste de perseguir além disso
    float memoria = 8.0f;            // s que lembra de quem o feriu
    float pastar = 0.55f;            // chance de pastar a cada pausa
    float pastarMin = 3.0f;          // s pastando
    float pastarMax = 8.0f;
    bool voa = false;                // foge decolando
    float alturaVoo = 6.0f;          // m
    float multCorrida = 1.7f;
    std::array<uint8_t, 3> brilho{0, 0, 0};  // halo de luz em volta (0 = sem)
    float brilhoForca = 0.0f;        // 0..1
    float brilhoRaio = 1.6f;         // m
    FaunaTaming doma;
    // Texto do glossário e dos avisos (dados, não código)
    std::string habito;              // "Vive em manadas na estepe, ..."
    std::string aviso_aparece;       // balão quando a lua certa chega e ela surge
    bool noturna() const { return !luas.empty(); }
    bool aparece(const std::string& luaId) const;
};

struct LunarMoon {
    std::string id;
    std::string nome;
    std::string descricao;
    int indice = 0;                  // posição em mundos.json > luas (azimute/cor no céu)
    std::array<uint8_t, 3> cor{230, 235, 255};
};

// Ciclo lunar: a cada `duracao` segundos a lua em vigília muda (pela ordem de
// `luas`). Algumas espécies só aparecem sob certas luas.
struct LunarCycle {
    float duracao = 150.0f;
    std::string aviso = "{lua} em vigília";
    std::vector<LunarMoon> luas;

    int indiceEm(float t) const;                 // lua em vigília no instante t (s)
    float restanteEm(float t) const;             // s até a próxima troca
    const LunarMoon* find(const std::string& id) const;
};

struct FaunaRules {
    float distanciaMinJogador = 22.0f;  // m: nada nasce a menos disso do jogador
    int tentativasPonto = 14;
    float raioRecolher = 34.0f;         // m: quem "dorme" (lua errada) só some a mais disso
    float graca = 30.0f;                // s até sumir à força depois da lua mudar
    float raioAtivo = 140.0f;           // m: além disso o bicho só fica parado (economiza IA)
    float cura = 1.0f;                  // fração de vida que volta ao desistir da briga
};

class FaunaDatabase {
public:
    // Lê fauna.json e registra as espécies em `mobs` (como MobDef::fauna).
    bool loadFromFile(const std::string& path, MobDatabase& mobs, std::string* err = nullptr);
    bool loadFromJson(const Json& root, MobDatabase& mobs, std::string* err = nullptr);

    const FaunaSpec* find(const std::string& id) const;
    const std::vector<FaunaSpec>& all() const { return especies_; }
    const LunarCycle& ciclo() const { return ciclo_; }
    const FaunaRules& regras() const { return regras_; }
    size_t size() const { return especies_.size(); }

private:
    std::vector<FaunaSpec> especies_;
    LunarCycle ciclo_;
    FaunaRules regras_;
};

} // namespace warlock
