#pragma once

#include <string>
#include <vector>

#include "city/CityDefs.hpp"
#include "city/CityLayout.hpp"
#include "core/Math.hpp"
#include "data/Json.hpp"

namespace warlock {

// [interiores] Prédios em que dá para entrar (interiores.json, issue #180). A sala fica no mesmo
// mundo, longe da cidade; a porta na fachada e a porta de dentro levam de uma à outra. Posições do
// JSON são locais: origem no meio do piso, +Z para o fundo, porta no meio da parede de -Z.

// Peça sólida simples (pilar, vitrine, fornalha): caixa com cor e brilho próprios.
struct InteriorBlock {
    Vec3 pos;                 // centro da base
    Vec3 tamanho{1, 1, 1};
    Rgb cor{120, 120, 130};
    float brilho = 0.0f;
    bool colide = true;
};

// Móvel: modelo do catálogo (modelos_cidade.json).
struct InteriorProp {
    std::string modelo;
    Vec3 pos;
    float yaw = 0.0f;
    bool colide = true;       // só vale se o modelo também colide
};

struct InteriorSign {
    std::string texto;
    Vec3 pos;
    float yaw = 0.0f;         // direção para onde o texto olha
    float largura = 3.0f;
    float altura = 0.8f;
    Rgb cor;
};

// Balcão: onde um NPC atende. `yaw` aponta para o lado do cliente; o NPC fica do outro lado.
struct InteriorCounter {
    std::string id;
    std::string nome;
    Vec3 pos;
    float yaw = 0.0f;
    float largura = 3.0f;
    Rgb cor{0, 229, 255};
};

// Lugar solto para um NPC, sem balcão.
struct InteriorSpot {
    std::string id;
    Vec3 pos;
    float yaw = 0.0f;
};

struct InteriorDef {
    std::string id;
    std::string nome;
    std::string promptEntrar;
    // Fachada: o prédio de um destes modelos, no distrito, mais perto do ponto de partida.
    std::string mundo = "nexo";
    std::string distrito;
    std::vector<std::string> modelos;
    std::string letreiro;
    Rgb cor{0, 229, 255};
    // Sala
    float largura = 16.0f;       // X
    float profundidade = 12.0f;  // Z
    float altura = 5.0f;
    std::string texPiso, texParede, texTeto;
    Rgb corPiso{255, 255, 255}, corParede{255, 255, 255}, corTeto{255, 255, 255};
    AmbienceDefs ambiente;
    std::vector<CityLight> luzes;
    std::vector<InteriorBlock> blocos;
    std::vector<InteriorProp> moveis;
    std::vector<InteriorSign> letreiros;
    std::vector<InteriorCounter> balcoes;
    std::vector<InteriorSpot> pontos;
};

struct InteriorTexts {
    std::string sair = "Sair para a rua";
};

class InteriorDatabase {
public:
    bool loadFromJson(const Json& root, const CityDefs& catalogo, std::string* err = nullptr);
    const std::vector<InteriorDef>& all() const { return defs_; }
    const InteriorDef* find(const std::string& id) const;
    float alcancePorta() const { return alcance_; }
    const InteriorTexts& texts() const { return textos_; }

private:
    std::vector<InteriorDef> defs_;
    InteriorTexts textos_;
    float alcance_ = 1.9f;
};

// Um interior já colocado no mundo atual.
struct InteriorSite {
    const InteriorDef* def = nullptr;
    int predio = -1;       // índice em CityLayout::instancias
    Vec3 porta;            // pé da porta, no meio da fachada
    Vec3 normal{0, 0, 1};  // para fora do prédio
    Vec3 degrau;           // onde se surge ao sair (e o que o save guarda)
    Vec3 centro;           // origem da sala no mundo

    Vec3 toWorld(const Vec3& local) const { return centro + local; }
    AABB sala() const;
    Vec3 portaDentro() const { return toWorld({0.0f, 0.0f, -def->profundidade * 0.5f}); }
    Vec3 entrada() const { return toWorld({0.0f, 0.0f, -def->profundidade * 0.5f + 2.6f}); }
};

struct InteriorAvoid {
    Vec3 pos;
    float raio = 3.0f;
};

// Escolhe o prédio de cada interior do mundo. Mesma cidade e mesmos `evitar` = mesmos prédios.
std::vector<InteriorSite> placeInteriors(const InteriorDatabase& db, const std::string& mundo, const CityLayout& cidade,
                                         const CityDefs& catalogo, const std::vector<InteriorAvoid>& evitar,
                                         std::vector<std::string>* avisos = nullptr);

// Paredes, teto, móveis, balcões e a moldura da porta na fachada.
std::vector<AABB> interiorColliders(const InteriorSite& s, const CityDefs& catalogo);
// Índice do interior cuja sala contém o ponto (-1 = nenhum).
int interiorAt(const std::vector<InteriorSite>& sites, const Vec3& p);
int interiorIndex(const std::vector<InteriorSite>& sites, const std::string& id);
// Lugar de um NPC: o id de um balcão (fica atrás dele, olhando o cliente) ou de um ponto solto.
bool interiorSpot(const InteriorSite& s, const std::string& ponto, Vec3& pos, float& yaw);

// Save: extra["interior"]. A posição principal do save é sempre a calçada em frente à porta.
Json interiorToJson(const InteriorSite& s, const Vec3& pos, float yaw);
// Devolve o índice do interior salvo (-1 = estava na rua ou o interior não existe mais). Posição
// fora da sala ou dentro de um móvel vira a entrada.
int interiorFromJson(const Json& j, const std::vector<InteriorSite>& sites, const CityDefs& catalogo, Vec3& pos, float& yaw);

} // namespace warlock
