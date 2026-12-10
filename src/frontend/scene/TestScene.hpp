#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "world/World.hpp"

namespace warlock::fe {

// [jogabilidade] CENA DE TESTE TEMPORÁRIA. Chão de asfalto, alguns prédios e
// carros .glb com colliders e uma iluminação simples, só para testar
// movimento, câmera e colisão enquanto a cidade de verdade não chega.
// Para remover: apague esta pasta e o Game::buildTestScene().
class TestScene {
public:
    TestScene() = default;
    ~TestScene();
    TestScene(const TestScene&) = delete;
    TestScene& operator=(const TestScene&) = delete;

    void build(const std::string& assetsDir, World& world);
    void unload();
    void draw() const;
    Shader shader() const { return shader_; }
    Color skyColor() const { return Color{18, 16, 38, 255}; }

private:
    struct Piece {
        int model = 0;
        Vector3 pos{};
        float rotY = 0.0f;  // graus, múltiplo de 90
        float scale = 1.0f;
    };

    int loadModel(const std::string& path);
    void place(World& world, int model, Vector3 pos, float rotY, float scale, bool collide = true);

    std::vector<Model> models_;
    std::vector<Piece> pieces_;
    Model ground_{};
    Texture2D groundTex_{};
    Shader shader_{};
    bool built_ = false;
};

} // namespace warlock::fe
