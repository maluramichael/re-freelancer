#include "render/world_light.h"

namespace fl {
namespace {

Vec3 ambient_at(Vec3 ambient, const std::vector<Nebula>& nebulae, Vec3 point) {
    for (const Nebula& nebula : nebulae) {
        const float share = nebula.share(point);
        if (share <= 0) continue;
        return nebula.ambient ? ambient + (*nebula.ambient - ambient) * share : ambient;
    }
    return ambient;
}

// The original looks for its four lights on the map, from above, and only then asks how far away they really are
// (0x00537f40, 0x00410a40).
bool on_the_map(const SystemLight& light, const LitPlace& place) {
    const float x = place.position.x - light.position.x, z = place.position.z - light.position.z;
    const float reach = light.range + place.radius;
    return x * x + z * z < reach * reach;
}

bool reaches(const SystemLight& light, const LitPlace& place) {
    if (!light.point && light.curve.empty()) return true;
    return length(place.position - light.position) < light.range + place.radius;
}

SceneLight as_seen_from(const SystemLight& light, Vec3 point) {
    const Vec3 way = light.position - point;
    const float distance = length(way);
    SceneLight seen;
    seen.color = light.color * light.strength(distance);
    seen.point = light.point;
    seen.range = light.range;
    seen.fading = light.attenuation;
    if (light.point)
        seen.at = light.position;
    else if (light.curve.empty() || distance <= 0)
        seen.at = light.direction * -1.0f;
    else
        seen.at = way * (1.0f / distance);
    return seen;
}

}  // namespace

LitPlace place_of(const Model& model, const Mat4& world) {
    Vec3 center;
    float radius = 0;
    model_bounds(model, center, radius);
    return {transform_point(world, {}), length(center) + radius};
}

SceneLighting lighting_at(const SystemLights& system, const std::vector<Nebula>& nebulae, const LitPlace& place) {
    SceneLighting lighting;
    lighting.ambient = ambient_at(system.ambient, nebulae, place.position);
    lighting.count = 0;
    size_t looked_at = 0;
    for (const SystemLight& light : system.lights) {
        if (looked_at == SceneLighting::kMost) break;
        if (!on_the_map(light, place)) continue;
        ++looked_at;
        if (!reaches(light, place)) continue;
        const SceneLight seen = as_seen_from(light, place.position);
        if (seen.color.x + seen.color.y + seen.color.z < 1.0f / 255.0f) continue;
        lighting.lights[lighting.count++] = seen;
    }
    return lighting;
}

}  // namespace fl
