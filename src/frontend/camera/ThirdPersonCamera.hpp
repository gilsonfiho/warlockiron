#pragma once

#include "entity/Entity.hpp"
#include "raylib.h"
#include "world/World.hpp"

namespace warlock::fe {

// Câmera orbital em terceira pessoa: mouse gira (cursor travado), roda dá
// zoom suave, alvo na altura do ombro com amortecimento, pitch limitado e
// anti-clipping via World::raycast (aproxima quando um prédio fica no meio).
// Alt segura o cursor livre. Analógico direito do gamepad também gira.
class ThirdPersonCamera {
public:
    struct Settings {
        float sensibilidadeMouse = 0.0025f;  // rad por pixel
        float sensibilidadeGamepad = 2.6f;   // rad/s no máximo do analógico
        float pitchMin = -0.45f;             // olhando de baixo
        float pitchMax = 1.25f;              // olhando de cima
        float distanciaMin = 1.6f;
        float distanciaMax = 10.0f;
        float distanciaInicial = 4.8f;
        float passoZoom = 0.7f;              // metros por clique da roda
        float suavidadeZoom = 10.0f;
        float suavidadeSeguirXZ = 16.0f;
        float suavidadeSeguirY = 7.0f;       // pulo não chacoalha a câmera
        float alturaOmbro = 0.88f;           // fração da altura do personagem
        float margemParede = 0.25f;
        float alturaMinima = 0.25f;          // não entra no chão
        float fovy = 60.0f;
    };

    ThirdPersonCamera();

    // Posiciona atrás do personagem, sem amortecimento.
    void reset(const Entity& alvo);
    void update(float dt, const Entity& alvo, const World& world);

    const Camera3D& camera() const { return camera_; }
    float yaw() const { return yaw_; }  // para onde a câmera olha no plano XZ
    float pitch() const { return pitch_; }
    void setYawPitch(float yaw, float pitch);
    void resetZoom();
    // [montarias] foco mais alto e distância extra enquanto montado (0, 0 = a pé)
    void setMountOffset(float altura, float distancia) {
        pedidoAltura_ = altura;
        pedidoDistancia_ = distancia;
    }  // volta para settings().distanciaInicial

    // Trava/libera o cursor (menus devem liberar).
    void setCursorLocked(bool locked);
    bool cursorLocked() const { return locked_; }
    void setEnabled(bool enabled) { enabled_ = enabled; }

    Settings& settings() { return settings_; }

private:
    Vector3 focusPoint(const Entity& alvo) const;

    Settings settings_;
    Camera3D camera_{};
    float yaw_ = 0.0f;
    float pitch_ = 0.35f;
    float distanciaAlvo_ = 4.8f;   // pedida pela roda
    float distanciaZoom_ = 4.8f;   // suavizada
    float distanciaAtual_ = 4.8f;  // após anti-clipping
    Vector3 foco_{};
    float extraAltura_ = 0.0f;  // [montarias]
    float pedidoAltura_ = 0.0f, pedidoDistancia_ = 0.0f;    // [montarias]
    bool locked_ = false;
    bool wantLocked_ = true;
    bool enabled_ = true;
    bool initialized_ = false;
};

} // namespace warlock::fe
