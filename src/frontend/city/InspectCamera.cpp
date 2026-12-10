#include "city/InspectCamera.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace warlock::fe {

void InspectCamera::reset(Vector3 centro, float raio) {
    centro_ = centro;
    raio_ = raio;
    iniciada_ = false;
}

void InspectCamera::fix(Camera3D& cam, Vector3 pos, Vector3 alvo) {
    fixa_ = true;
    cam.position = pos;
    cam.target = alvo;
    cam.up = {0, 1, 0};
}

void InspectCamera::update(float dt, Camera3D& cam) {
    if (fixa_) return;
    const bool alterna = IsKeyPressed(KEY_TAB);
    if (alterna) livre_ = !livre_;
    if ((alterna || !iniciada_) && livre_) {
        pos_ = cam.position;
        {
            const Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
            yaw_ = std::atan2(f.x, f.z);
            pitch_ = std::asin(Clamp(f.y, -1.0f, 1.0f));
        }
    }
    iniciada_ = true;
    cam.up = {0, 1, 0};
    if (!livre_) {
        // Órbita lenta, oscilando a altura para mostrar ruas e telhados.
        angulo_ += dt * 0.06f;
        const float altura = 26.0f + 10.0f * std::sin(angulo_ * 1.7f);
        const float r = raio_ * (0.75f + 0.25f * std::sin(angulo_ * 0.9f));
        cam.position = {centro_.x + std::sin(angulo_) * r, altura, centro_.z + std::cos(angulo_) * r};
        cam.target = {centro_.x + std::sin(angulo_ + 1.2f) * r * 0.35f, 4.0f,
                      centro_.z + std::cos(angulo_ + 1.2f) * r * 0.35f};
        return;
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        const Vector2 d = GetMouseDelta();
        yaw_ -= d.x * 0.003f;
        pitch_ = Clamp(pitch_ - d.y * 0.003f, -1.5f, 1.5f);
    }
    const Vector3 f{std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), std::cos(yaw_) * std::cos(pitch_)};
    const Vector3 r = Vector3Normalize(Vector3CrossProduct(f, {0, 1, 0}));
    float vel = IsKeyDown(KEY_LEFT_SHIFT) ? 40.0f : 12.0f;
    vel *= dt;
    if (IsKeyDown(KEY_W)) pos_ = Vector3Add(pos_, Vector3Scale(f, vel));
    if (IsKeyDown(KEY_S)) pos_ = Vector3Subtract(pos_, Vector3Scale(f, vel));
    if (IsKeyDown(KEY_D)) pos_ = Vector3Add(pos_, Vector3Scale(r, vel));
    if (IsKeyDown(KEY_A)) pos_ = Vector3Subtract(pos_, Vector3Scale(r, vel));
    if (IsKeyDown(KEY_E)) pos_.y += vel;
    if (IsKeyDown(KEY_Q)) pos_.y = std::max(0.5f, pos_.y - vel);
    cam.position = pos_;
    cam.target = Vector3Add(pos_, f);
}

} // namespace warlock::fe
