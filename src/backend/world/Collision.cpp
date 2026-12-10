#include "world/Collision.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace warlock {

bool resolveCircleAABB(Vec3& center, float radius, const AABB& box, Vec3* outNormal) {
    const float cx = clampf(center.x, box.min.x, box.max.x);
    const float cz = clampf(center.z, box.min.z, box.max.z);
    float dx = center.x - cx;
    float dz = center.z - cz;
    const float d2 = dx * dx + dz * dz;
    if (d2 >= radius * radius) return false;

    if (d2 > 1e-8f) {
        const float d = std::sqrt(d2);
        const float push = radius - d;
        dx /= d;
        dz /= d;
        center.x += dx * push;
        center.z += dz * push;
        if (outNormal) *outNormal = {dx, 0.0f, dz};
        return true;
    }

    // Centro dentro da caixa: sai pelo lado mais próximo.
    const float left = center.x - box.min.x;
    const float right = box.max.x - center.x;
    const float back = center.z - box.min.z;
    const float front = box.max.z - center.z;
    const float m = std::min({left, right, back, front});
    Vec3 n;
    if (m == left) { center.x = box.min.x - radius; n = {-1, 0, 0}; }
    else if (m == right) { center.x = box.max.x + radius; n = {1, 0, 0}; }
    else if (m == back) { center.z = box.min.z - radius; n = {0, 0, -1}; }
    else { center.z = box.max.z + radius; n = {0, 0, 1}; }
    if (outNormal) *outNormal = n;
    return true;
}

float segmentAABB(const Vec3& from, const Vec3& to, const AABB& box) {
    const float o[3] = {from.x, from.y, from.z};
    const float d[3] = {to.x - from.x, to.y - from.y, to.z - from.z};
    const float mn[3] = {box.min.x, box.min.y, box.min.z};
    const float mx[3] = {box.max.x, box.max.y, box.max.z};
    float tmin = 0.0f;
    float tmax = 1.0f;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (o[i] < mn[i] || o[i] > mx[i]) return 2.0f;
            continue;
        }
        float t1 = (mn[i] - o[i]) / d[i];
        float t2 = (mx[i] - o[i]) / d[i];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return 2.0f;
    }
    return tmin;
}

} // namespace warlock
