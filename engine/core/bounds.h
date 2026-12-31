#pragma once
#include <limits>

#include "core/math.h"

namespace fl {

struct Sphere {
    Vec3 center;
    float radius = -1;  // unknown
};

struct Bounds3 {
    static constexpr float kInfinity = std::numeric_limits<float>::infinity();
    Vec3 low{kInfinity, kInfinity, kInfinity};
    Vec3 high{-kInfinity, -kInfinity, -kInfinity};

    void include(Vec3 point, float radius = 0) {
        low = {std::min(low.x, point.x - radius), std::min(low.y, point.y - radius), std::min(low.z, point.z - radius)};
        high = {std::max(high.x, point.x + radius), std::max(high.y, point.y + radius),
                std::max(high.z, point.z + radius)};
    }

    bool empty() const { return low.x > high.x; }
};

// The largest absolute row sum of A^T A bounds the squared stretch, including skewed transforms.
inline float stretch(const Mat4& transform) {
    const Vec3 x = transform_direction(transform, {1, 0, 0});
    const Vec3 y = transform_direction(transform, {0, 1, 0});
    const Vec3 z = transform_direction(transform, {0, 0, 1});
    const float xy = std::fabs(dot(x, y)), xz = std::fabs(dot(x, z)), yz = std::fabs(dot(y, z));
    return std::sqrt(std::max({dot(x, x) + xy + xz, dot(y, y) + xy + yz, dot(z, z) + xz + yz}));
}

}  // namespace fl
