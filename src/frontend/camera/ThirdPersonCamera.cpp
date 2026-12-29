#include "camera/ThirdPersonCamera.hpp"

#include <algorithm>
#include <cmath>

#include "core/Controls.hpp"

namespace warlock::fe {

ThirdPersonCamera::ThirdPersonCamera() {
    camera_.up = Vector3{0.0f, 1.0f, 0.0f};
    camera_.fovy = settings_.fovy;
    camera_.projection = CAMERA_PERSPECTIVE;
    distanciaAlvo_ = distanciaZoom_ = distanciaAtual_ = settings_.distanciaInicial;
}

Vector3 ThirdPersonCamera::focusPoint(const Entity& alvo) const {
    return Vector3{alvo.pos.x, alvo.pos.y + alvo.altura * settings_.alturaOmbro * (alvo.agachado ? 0.75f : 1.0f) + extraAltura_, alvo.pos.z};
}

void ThirdPersonCamera::setYawPitch(float yaw, float pitch) {
    yaw_ = yaw;
    pitch_ = clampf(pitch, settings_.pitchMin, settings_.pitchMax);
}

void ThirdPersonCamera::resetZoom() {
    distanciaAlvo_ = distanciaZoom_ = distanciaAtual_ =
        clampf(settings_.distanciaInicial, settings_.distanciaMin, settings_.distanciaMax);
}

void ThirdPersonCamera::reset(const Entity& alvo) {
    yaw_ = alvo.yaw;
    foco_ = focusPoint(alvo);
    initialized_ = true;
}

void ThirdPersonCamera::setCursorLocked(bool locked) {
    wantLocked_ = locked;
    // Menus liberam na hora (update pode nem ser chamado sem jogador).
    if (!locked && locked_) {
        EnableCursor();
        locked_ = false;
    }
}

void ThirdPersonCamera::update(float dt, const Entity& alvo, const World& world) {
    if (!initialized_) reset(alvo);
    const Settings& s = settings_;

    // Cursor: travado durante o jogo; Alt (segurado) ou janela sem foco libera.
    const bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
    const bool travar = enabled_ && wantLocked_ && !alt && IsWindowFocused();
    if (travar != locked_) {
        if (travar) DisableCursor();
        else EnableCursor();
        locked_ = travar;
    }

    if (enabled_) {
        if (locked_) {
            const Vector2 d = GetMouseDelta();
            yaw_ -= d.x * s.sensibilidadeMouse;
            pitch_ += d.y * s.sensibilidadeMouse;
        }
        if (IsGamepadAvailable(0)) {
            float gx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X);
            float gy = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y);
            if (std::fabs(gx) < 0.15f) gx = 0.0f;
            if (std::fabs(gy) < 0.15f) gy = 0.0f;
            yaw_ -= gx * s.sensibilidadeGamepad * dt;
            pitch_ += gy * s.sensibilidadeGamepad * 0.7f * dt;
        }
        const float roda = GetMouseWheelMove();
        if (roda != 0.0f) {
            distanciaAlvo_ = clampf(distanciaAlvo_ - roda * s.passoZoom, s.distanciaMin, s.distanciaMax);
        }
    }
    pitch_ = clampf(pitch_, s.pitchMin, s.pitchMax);
    yaw_ = std::remainder(yaw_, 2.0f * kPi);

    // Segue o jogador com amortecimento (mais suave no eixo vertical).
    const Vector3 alvoFoco = focusPoint(alvo);
    const float kxz = smoothFactor(s.suavidadeSeguirXZ, dt);
    const float ky = smoothFactor(s.suavidadeSeguirY, dt);
    foco_.x += (alvoFoco.x - foco_.x) * kxz;
    foco_.z += (alvoFoco.z - foco_.z) * kxz;
    foco_.y += (alvoFoco.y - foco_.y) * ky;

    // [montarias] montado: foco mais alto e câmera mais longe (suave)
    extraAltura_ += (pedidoAltura_ - extraAltura_) * smoothFactor(4.0f, dt);
    distanciaZoom_ += (distanciaAlvo_ + pedidoDistancia_ - distanciaZoom_) * smoothFactor(s.suavidadeZoom, dt);

    // Direção da câmera até o foco.
    const float cp = std::cos(pitch_);
    const Vec3 olhar{std::sin(yaw_) * cp, -std::sin(pitch_), std::cos(yaw_) * cp};
    const Vec3 foco{foco_.x, foco_.y, foco_.z};

    // Anti-clipping: raio do foco até a posição desejada (+ margem).
    const float alcance = distanciaZoom_ + s.margemParede;
    const Vec3 longe = foco - olhar * alcance;
    const float t = world.raycast(foco, longe);
    float permitida = distanciaZoom_;
    if (t <= 1.0f) permitida = std::max(0.3f, t * alcance - s.margemParede);
    if (permitida < distanciaAtual_) {
        distanciaAtual_ = permitida;  // aproxima na hora para não atravessar a parede
    } else {
        distanciaAtual_ += (permitida - distanciaAtual_) * smoothFactor(5.0f, dt);
    }

    Vec3 pos = foco - olhar * distanciaAtual_;
    if (pos.y < s.alturaMinima) pos.y = s.alturaMinima;

    camera_.position = Vector3{pos.x, pos.y, pos.z};
    camera_.target = foco_;
    camera_.fovy = s.fovy;
}

} // namespace warlock::fe
