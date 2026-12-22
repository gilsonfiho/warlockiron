#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "core/Random.hpp"
#include "data/Json.hpp"
#include "npc/Npc.hpp"
#include "race/Race.hpp"

namespace warlock {

// Família do mob (para descrição, glossário e futuras fraquezas).
// [#82] Fera = animal bravo; Humanoide = gente de armas (bandido, xamã, capitão).
enum class MobType { CriaturaMagica, Drone, Robo, Mutante, Fera, Humanoide };

const char* mobTypeName(MobType t);
bool parseMobType(const std::string& s, MobType& out);

// [fendas] Lado de onde o mob vem: o mundo arcano, o tecnológico ou a fusão dos dois.
enum class MobOrigin { Arcano, Tecnologico, Hibrido };

const char* mobOriginName(MobOrigin o);   // id em JSON: arcano | tecnologico | hibrido
bool parseMobOrigin(const std::string& s, MobOrigin& out);

// Definição de um mob, lida de assets/data/mobs.json. O corpo (física e
// resistências) vem da raça base; vida, dano, velocidade e visual são do mob.
struct MobDef {
    std::string id;
    std::string nome;
    std::string descricao;
    MobType tipo = MobType::CriaturaMagica;
    MobOrigin origem = MobOrigin::Hibrido;  // [fendas] arcano | tecnologico | hibrido
    std::string distrito;    // centro_neon | zona_industrial | bosque_sintetico
    int nivel = 1;

    // Corpo e visual
    std::string raca;        // raça base: altura, colisão, resistências e animações
    std::string modelo;      // opcional: .glb que substitui o modelo da raça
    RaceAnimNames anim;      // opcional: nomes das animações do modelo próprio
    bool temAnim = false;
    float escala = 1.0f;     // tamanho em relação à raça base
    bool temTinta = false;
    std::array<uint8_t, 3> tinta{255, 255, 255};

    // Atributos (no nível 1; o nível escala vida e dano pelas regras)
    float vida = 60.0f;
    float energia = 60.0f;
    float dano = 1.0f;       // multiplicador do dano da arma
    std::string arma;        // id em combate.json; vazio = arma da raça
    float velocidade = 0.0f; // m/s; 0 = da raça
    float defesa = 0.0f;     // [#82] pontos de defesa (como a do equipamento): pedra e armadura seguram dano
    float voo = 0.0f;        // [#82] m de elevação só visual (gárgula e bichos que pairam)

    // Comportamento
    NpcBehavior comportamento = NpcBehavior::Vagando;
    float raioVagar = 7.0f;
    std::vector<Vec3> patrulha;  // relativa ao ponto de nascimento
    float ritmo = 0.45f;
    bool agressivo = true;   // false: só revida
    float percepcao = 0.0f;  // m; 0 = raio_agressao de combate.json

    // Recompensa
    int xp = 10;             // XP com o jogador no mesmo nível (progressao.json ajusta pela diferença)
    std::string drops;       // id da tabela em drops.json

    // [fauna] Animal do mundo (fauna.json): a IA é do FaunaSystem, não dos NPCs hostis.
    bool fauna = false;
};

// Lê um mob de um objeto JSON (mesmo formato de mobs.json; fauna.json reaproveita).
// Lança std::exception se algum campo for inválido.
MobDef parseMobDef(const Json& j);

// Uma área de spawn: um distrito com uma lista sorteada de mobs.
struct MobAreaEntry {
    std::string mob;
    float peso = 1.0f;
};

struct MobArea {
    std::string id;
    std::string distrito;
    std::string mundo = "nexo";     // [eldoria] mundo onde a área existe (mundos.json)
    std::vector<MobAreaEntry> mobs;
    int max = 4;                    // vivos ao mesmo tempo (contando corpos)
    float respawn = 30.0f;          // s entre a vaga abrir e o próximo nascer
    float distanciaMinJogador = -1; // m; < 0 = regra geral
};

struct MobRules {
    float escalaVidaNivel = 0.15f;  // +15% de vida por nível acima do 1
    float escalaDanoNivel = 0.08f;  // +8% de dano por nível acima do 1
    float tempoCorpo = 6.0f;        // s que o corpo fica no chão antes de sumir
    float distanciaMinJogador = 24.0f;
    int tentativasPonto = 12;       // pontos sorteados antes de desistir do spawn
    std::string faccao = "criaturas";
};

class MobDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // Acha em mobs.json e na fauna ([fauna]).
    const MobDef* find(const std::string& id) const;
    // Só os mobs de mobs.json; a fauna fica em fauna().
    const std::vector<MobDef>& all() const { return mobs_; }
    const std::vector<MobDef>& fauna() const { return fauna_; }
    // [fauna] Registra um animal (id novo; vira MobDef::fauna). false + err se o id já existir.
    bool addFauna(MobDef def, std::string* err = nullptr);
    void clearFauna() { fauna_.clear(); }
    const std::vector<MobArea>& areas() const { return areas_; }
    const MobRules& regras() const { return regras_; }
    size_t size() const { return mobs_.size(); }

    // Vida e multiplicador de dano já escalados pelo nível.
    float vidaNoNivel(const MobDef& m) const;
    float danoNoNivel(const MobDef& m) const;

    // NpcDef equivalente: o mob anda e briga pela mesma IA dos NPCs hostis.
    NpcDef toNpcDef(const MobDef& m) const;

private:
    std::vector<MobDef> mobs_;
    std::vector<MobDef> fauna_;  // [fauna]
    std::vector<MobArea> areas_;
    MobRules regras_;
};

// Tabelas de saque (drops.json). Cada item rola a própria chance.
struct DropEntry {
    std::string item;
    float chance = 1.0f;
    int min = 1;
    int max = 1;
};

struct DropTable {
    std::string id;
    std::vector<DropEntry> itens;
};

// Um item sorteado (id em itens.json).
struct DropRoll {
    std::string item;
    int quantidade = 0;
};

class DropDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    // [fauna] Acrescenta as tabelas de `root.tabelas` (mesmo formato de drops.json; ids novos).
    bool appendFromJson(const Json& root, std::string* err = nullptr);

    const DropTable* find(const std::string& id) const;
    const std::vector<DropTable>& all() const { return tabelas_; }
    std::vector<DropRoll> roll(const std::string& tabela, Random& rng) const;

private:
    std::vector<DropTable> tabelas_;
};

} // namespace warlock
