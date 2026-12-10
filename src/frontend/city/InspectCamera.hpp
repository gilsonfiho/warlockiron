#pragma once

#include "raylib.h"

namespace warlock::fe {

// Câmera de inspeção TEMPORÁRIA, só para visualizar a cidade enquanto a
// câmera em terceira pessoa não chega. Duas formas:
// - orbital automática lenta (padrão);
// - livre (Tab alterna): botão direito + mouse olha, WASD anda, Q/E sobe e
//   desce, Shift acelera.
// Remover: apagar estes arquivos e o bloco "// [cidade] câmera de inspeção"
// em Game.cpp.
class InspectCamera {
public:
    void reset(Vector3 centro, float raio);
    void update(float dt, Camera3D& cam);
    // Fixa a câmera (prints automáticos); desliga a órbita.
    void fix(Camera3D& cam, Vector3 pos, Vector3 alvo);
    bool livre() const { return livre_; }

private:
    Vector3 centro_{};
    float raio_ = 90.0f;
    float angulo_ = 0.6f;
    bool livre_ = false;
    bool fixa_ = false;
    float yaw_ = 0.0f;
    float pitch_ = -0.2f;
    Vector3 pos_{};
};

} // namespace warlock::fe
