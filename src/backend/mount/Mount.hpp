#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

class World;
struct Entity;

// [montarias] Uma montaria (assets/data/montarias.json, issue #39). O backend
// usa velocidades, voo e nível; o frontend usa modelo, animações, sela e asas.
struct MountAnims {
    std::string parado;  // vazio = primeiro quadro de andar
    std::string andar;
    std::string correr;
    std::string voar;        // pairando ou voando devagar
    std::string voarRapido;  // voo em velocidade
};

// [montarias] Peça do .glb recolorida e/ou com brilho próprio (implantes,
// óptica e filetes neon). malha: trecho do nome do nó, da malha ou do material.
struct MountPart {
    std::string malha;
    bool temCor = false;
    std::array<uint8_t, 3> cor{255, 255, 255};
    float emissivo = 0.0f;  // 0..1: brilha no escuro
};

// [montarias] Marcha terrestre (passo, trote, galope...): clipe do .glb e a
// velocidade em que as patas dele acompanham o chão sem patinar.
struct MountGait {
    std::string clipe;
    float natural = 1.0f;    // m/s com a animação em ritmo normal
    float ate = 1000.0f;     // m/s: acima disso passa à marcha seguinte
    float inclinacao = 0.0f; // graus que o cavaleiro se inclina para a frente
};

// [sopro] Sopro de fogo (bloco "sopro" de montarias.json, issue #178; regras em MountBreath).
struct BreathDef {
    std::string nome;
    int nivel = 1;              // nível do jogador que libera
    float dano = 0.0f;          // por acerto, antes da escala de nível (0 = a montaria não cospe fogo)
    std::string tipoDano = "arcano";
    float intervalo = 0.25f;    // s entre acertos no mesmo alvo
    float preparo = 0.5f;       // s com a cabeça recuada antes do jato
    float duracao = 2.0f;       // s de jato
    float energia = 0.0f;       // gasta a cada sopro, no início
    float recarga = 10.0f;      // s entre sopros, contados do início
    float alcance = 16.0f;      // m
    float angulo = 22.0f;       // graus de abertura do cone
    float velocidade = 24.0f;   // m/s com que a chama avança
    float raioImpacto = 2.6f;   // m: fogo espalhado onde o jato bate
    std::string efeito;         // combate.json, "efeitos"
    float potencia = 1.0f;
    Vec3 boca{0.0f, 2.0f, 2.0f};  // m, relativo aos pés da montaria (+z = frente)
    std::array<uint8_t, 3> cor{255, 120, 30};
    bool ativo() const { return dano > 0.0f; }
};

struct MountDef {
    std::string id;
    std::string nome;
    std::string lore;
    std::string modelo;          // .glb relativo a assets/
    int nivel = 1;               // nível mínimo do jogador
    bool voa = false;
    float velocidade = 7.0f;     // m/s andando
    float multCorrida = 1.7f;    // Shift
    float velocidadeVoo = 14.0f; // m/s no ar
    float subida = 6.0f;         // m/s de subida e descida
    float altitudeMax = 60.0f;   // m
    float aceleracao = 10.0f;    // m/s²
    float pulo = 7.0f;           // impulso do pulo (só terrestres)
    float raio = 0.7f;           // colisão montado
    float comprimento = 2.4f;    // m: maior medida no plano (comprimento ou envergadura)
    float pairar = 0.0f;         // m acima do chão parado (voadoras que não pousam)
    Vec3 sela{0.0f, 1.4f, 0.0f}; // onde o quadril do cavaleiro fica (m, relativo aos pés da montaria)
    std::string ossoSela;        // opcional: sela relativa a esse osso do .glb
    float ritmo = 1.0f;          // velocidade da animação
    Vec3 rotacao{};              // graus: corrige a orientação do .glb (frente em +Z, patas em -Y)
    MountAnims anim;
    std::vector<MountGait> marchas;  // da mais lenta à mais rápida; vazio = só andar/correr
    std::string ossoCorpo;       // com marchas: osso do tronco que a sela acompanha
    bool asas = false;           // asas de penas procedurais (hipogrifo)
    std::array<uint8_t, 3> tinta{255, 255, 255};
    std::array<uint8_t, 3> brilho{0, 0, 0};  // neon/runas (0 = sem)
    std::vector<MountPart> pecas;            // implantes e neon por peça do modelo
    std::vector<std::string> racasProibidas; // raças que não podem montar (ex.: robô no cavalo)
    bool exigeDoma = false;      // [fauna] só libera depois de domar a criatura selvagem (flag "domado:<id>")

    BreathDef sopro;             // [sopro]

    // Vazio = qualquer raça (o teste de nível fica à parte).
    bool permiteRaca(const std::string& racaId) const;
};

class MountDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);
    const std::vector<MountDef>& all() const { return mounts_; }
    const MountDef* find(const std::string& id) const;
    // Montarias que o nível libera e a raça pode usar, na ordem do JSON
    // (racaId vazio = sem filtro de raça). [fauna] As que exigem doma só entram se o
    // `domadas` (ids de montaria) as trouxer.
    std::vector<const MountDef*> unlocked(int nivel, const std::string& racaId = {},
                                          const std::set<std::string>* domadas = nullptr) const;

private:
    std::vector<MountDef> mounts_;
};

enum class MountResult { Ok, NaoExiste, Bloqueada, RacaIncompativel, Morto, NoAr, JaMontado, NaoMontado };

// Marcha para a velocidade (índice em `marchas`; -1 = sem marchas). `atual` dá uma
// folga nas trocas, para a montaria não oscilar entre duas marchas no limite.
int chooseGait(const MountDef& m, float velocidade, int atual);
// Ritmo da animação para as patas acompanharem o chão nessa velocidade.
float gaitRate(const MountGait& g, float velocidade);

// Montar e desmontar (o movimento montado fica em World::stepEntity).
MountResult mountUp(World& world, Entity& e, const MountDef& m);
MountResult dismount(World& world, Entity& e, bool forcar = false);

} // namespace warlock
