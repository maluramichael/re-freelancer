#include "render/visibility.h"

#include "re/frustum.h"

namespace fl {
namespace {

re::Frustum frustum_of(const Scene& scene, const Mat4& world) {
    return re::Frustum::from_column_vectors(clip_matrix(scene.projection, scene.view, world).m,
                                            re::ClipDepth::ZeroToOne);
}

re::FrustumPoint point(Vec3 p) {
    return {p.x, p.y, p.z};
}

}  // namespace

bool in_view(const Scene& scene, const Sphere& sphere, const Mat4& world) {
    if (!scene.culls() || !(sphere.radius >= 0)) return true;
    // Test in model space so nonuniformly scaled parts use the same clip transform as their vertices.
    const float radius = sphere.radius + 1e-5f * (1 + sphere.radius + length(sphere.center));
    return frustum_of(scene, world).intersects_sphere(point(sphere.center), radius);
}

bool in_view(const Scene& scene, const Bounds3& box) {
    if (!scene.culls()) return true;
    if (box.empty()) return false;
    const float margin = 1e-5f * (1 + std::max(length(box.low), length(box.high)));
    const Vec3 pad{margin, margin, margin};
    return frustum_of(scene, {}).intersects_box(point(box.low - pad), point(box.high + pad));
}

}  // namespace fl
