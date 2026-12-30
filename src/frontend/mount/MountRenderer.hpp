#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

#include "entity/Entity.hpp"
#include "mount/Mount.hpp"
#include "raylib.h"

namespace warlock::fe {

class Environment;

// Interpolação de poses e amostragem de um clipe no tempo (s), para os arquivos do MountRenderer.
Transform lerpT(const Transform& a, const Transform& b, float t);
void sample(const ModelAnimation& anim, float time, std::vector<Transform>& out);

// [montarias] Desenha a montaria sob o jogador montado (issue #39): modelo
// .glb animado com skinning na CPU (igual aos personagens), escalado para o
// comprimento do JSON, troca suave de animação (parado, andar, correr, voar)
// e asas de penas procedurais para o hipogrifo. Também dá a posição da sela.
class MountRenderer {
public:
    void load(const std::string& assetsDir, const MountDatabase& db);
    void unload();
    void setShader(Shader s);
    void update(const Entity& e, float dt);
    void draw(const Entity& e, Environment* env) const;
    // Posição da sela no mundo (onde o quadril do cavaleiro fica).
    Vector3 seatPosition(const Entity& e) const;
    // Inclinação do cavaleiro (x = para a frente, y = para o lado da curva, em rad).
    Vector2 riderLean(const Entity& e) const;
    // [sopro] Boca no mundo (com a pose de agora) e para onde o jato vai; false = montaria sem sopro.
    bool mouth(const Entity& e, Vector3* pos, Vector3* dir) const;
    // Montaria parada no chão para prints/previews (sem entidade).
    void drawStatic(const std::string& id, Vector3 pos, float yaw, float tempo, Environment* env = nullptr) const;

private:
    struct Asset {
        std::string path;
        Model model{};
        ModelAnimation* anims = nullptr;
        int animCount = 0;
        std::vector<Shader> originais;
        std::vector<std::string> nomes;  // por malha: "nó|malha|material" em minúsculas
    };
    struct Visual {
        const MountDef* def = nullptr;
        int asset = -1;
        float escala = 1.0f;
        float offsetY = 0.0f;
        Vector3 selaOsso{0, 0, 0};  // posição do osso da sela (m, montaria na origem)
        int parado = -1, andar = -1, correr = -1, voar = -1, voarRapido = -1;
        std::vector<int> marchas;   // clipe de cada marcha de def->marchas
        int corpo = -1;             // osso do tronco que a sela acompanha
        Transform corpoRef{};       // pose dele com a montaria parada
        // [sopro] ossos da pose do sopro (-1 = não tem) e a boca na pose de repouso
        std::array<int, 3> pescoco{-1, -1, -1};
        int cabeca = -1, mandibula = -1;
        std::vector<int> asas;
        Vector3 boca{0, 0, 0};
        std::vector<int> peca;      // por malha: índice em def->pecas (-1 = nenhuma)
    };
    struct Anim {
        int clip = -1;
        float t = 0.0f;
        int anterior = -1;
        float tAnterior = 0.0f;
        float mistura = 1.0f;  // 1 = só o clipe atual
        float bater = 0.0f;    // fase do bater de asas
        // [montarias] marchas (issue #123)
        int marcha = -1;
        float inclina = 0.0f;  // cavaleiro para a frente (rad)
        float curva = 0.0f;    // corpo inclinado para dentro da curva (rad)
        float empina = 0.0f;   // corpo acompanha o salto (rad, + = frente para cima)
        float yaw = 0.0f;
        bool temYaw = false;
        // [sopro] pesos 0..1 da pose do sopro, somada à animação
        float mira = 0.0f;       // cabeça na direção do jato
        float recuo = 0.0f;      // pescoço armado para trás (negativo = lançado à frente)
        float mandibula = 0.0f;
        float asas = 0.0f;       // asas erguidas (só no chão)
        float treme = 0.0f;      // s de jato
        Vector3 dir{0, 0, 1};    // direção do jato no espaço da montaria
    };

    int loadAsset(const std::string& path);
    int findClip(const Asset& a, const std::string& nome) const;
    void pose(const Asset& a, int clip, float t, int clipB, float tB, float peso,
              const Visual* v = nullptr, const Anim* s = nullptr) const;
    void skin(const Asset& a) const;
    void measure(Visual& v);
    // [sopro] (MountBreathPose.cpp)
    void findBreathBones(Visual& v) const;
    void updateBreath(const Entity& e, const Visual& v, Anim& s, float dt) const;
    void applyBreath(const Visual& v, const Anim& s) const;  // sobre poseA_
    void rotateBranch(const Asset& a, int osso, Quaternion q) const;
    // Escolhe a marcha, o ritmo e as inclinações; devolve o clipe alvo.
    int updateGait(const Visual& v, const Entity& e, Anim& s, float dt, float& ritmo) const;
    float clipLength(const Visual& v, int clip) const;
    // Rotação do corpo na curva e no salto (espaço da montaria, antes do yaw).
    static Matrix bodyLean(const Anim& s);
    Matrix transform(const Visual& v, Vector3 pos, float yaw, const Anim& s) const;
    void drawVisual(const Visual& v, const Anim& s, Vector3 pos, float yaw, bool noAr, float velocidade,
                    Environment* env) const;
    void buildWing();
    void drawWings(const Visual& v, const Anim& s, Vector3 pos, float yaw, bool noAr) const;

    std::vector<Asset> assets_;
    std::map<std::string, Visual> visuais_;
    std::map<EntityId, Anim> estados_;
    Shader shader_{};
    bool temShader_ = false;
    Model asa_{};
    Shader asaShader_{};
    bool temAsa_ = false;
    mutable std::vector<Transform> poseA_, poseB_;
    mutable std::vector<Matrix> ossos_;
};

} // namespace warlock::fe
