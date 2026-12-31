#pragma once
#include "render/scene.h"

namespace fl {

bool in_view(const Scene& scene, const Sphere& sphere, const Mat4& world);
bool in_view(const Scene& scene, const Bounds3& box);

}  // namespace fl
