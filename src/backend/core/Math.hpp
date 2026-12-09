#pragma once

#include <algorithm>
#include <cmath>

namespace warlock {

constexpr float kPi = 3.14159265358979323846f;

// Vetor 3D próprio do backend. O frontend converte para Vector3 da raylib.
// Convenção: Y para cima, chão no plano XZ, unidades em metros.
struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    constexpr bool operator==(const Vec3& o) const { return x == o.x && y == o.y && z == o.z; }
    constexpr bool operator!=(const Vec3& o) const { return !(*this == o); }
};

inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline float lengthXZ(const Vec3& v) { return std::sqrt(v.x * v.x + v.z * v.z); }
inline float distance(const Vec3& a, const Vec3& b) { return length(a - b); }
inline float distanceXZ(const Vec3& a, const Vec3& b) { return lengthXZ(a - b); }

inline Vec3 normalize(const Vec3& v) {
    const float len = length(v);
    return len > 1e-6f ? v / len : Vec3{};
}

inline Vec3 normalizeXZ(const Vec3& v) {
    const float len = lengthXZ(v);
    return len > 1e-6f ? Vec3{v.x / len, 0.0f, v.z / len} : Vec3{};
}

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline float clampf(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

// Ângulo em radianos no plano XZ. yaw = 0 olha para +Z.
inline float yawFromDirection(const Vec3& dir) { return std::atan2(dir.x, dir.z); }
inline Vec3 directionFromYaw(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

// Menor diferença entre dois ângulos, em [-pi, pi].
inline float angleDelta(float from, float to) {
    float d = std::fmod(to - from, 2.0f * kPi);
    if (d > kPi) d -= 2.0f * kPi;
    if (d < -kPi) d += 2.0f * kPi;
    return d;
}

// Caixa alinhada aos eixos (usada para colisão com prédios).
struct AABB {
    Vec3 min;
    Vec3 max;

    Vec3 center() const { return (min + max) * 0.5f; }
    Vec3 size() const { return max - min; }
    bool containsXZ(const Vec3& p) const {
        return p.x >= min.x && p.x <= max.x && p.z >= min.z && p.z <= max.z;
    }
};

} // namespace warlock
