#pragma once

#include "core/Math.hpp"
#include "raylib.h"

namespace warlock::fe {

inline Vector3 toRl(const Vec3& v) { return Vector3{v.x, v.y, v.z}; }
inline Vec3 fromRl(const Vector3& v) { return Vec3{v.x, v.y, v.z}; }

} // namespace warlock::fe
