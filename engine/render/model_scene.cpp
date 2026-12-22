#include "render/model_scene.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

// One level of one part, placed in the world.
struct Placement {
    const VMesh& mesh;
    const MeshRef& ref;
    Mat4 world;
};

// The names of the material types say what they do: "Oc" and "Ot" opacity, "Nebula" glows over what is there.
Blend blend_of(const std::string& type) {
    if (same_name(type, "Nebula")) return Blend::Add;
    return type.find("Oc") != std::string::npos || type.find("Ot") != std::string::npos ? Blend::Alpha : Blend::None;
}

void add_group(Scene& scene, const Placement& place, const MeshGroup& group, const MaterialLibrary& materials) {
    const size_t base = size_t{place.ref.start_vertex} + group.start_vertex;
    if (group.index_count < 3 || base >= place.mesh.vertices.size()) return;
    Draw draw;
    draw.vertices = place.mesh.vertices.data() + base;
    draw.vertex_count = place.mesh.vertices.size() - base;
    draw.indices = place.mesh.indices.data() + group.first_index;
    draw.index_count = group.index_count;
    draw.world = place.world;
    if (const Material* material = materials.material(group.material)) {
        draw.texture = materials.texture(material->texture);
        draw.color = material->color;
        draw.two_sided = material->two_sided;
        draw.blend = blend_of(material->type);
    }
    scene.draws.push_back(draw);
}

}  // namespace

void add_model(Scene& scene, const Model& model, const MaterialLibrary& materials, const Posed& at) {
    const std::vector<Mat4> placed = pose_parts(model, at.pose);
    for (size_t i = 0; i < model.parts.size(); ++i) {
        const ModelPart& part = model.parts[i];
        if (part.levels.empty()) continue;
        const MeshRef& ref = part.levels[0];
        const auto mesh = model.meshes.find(ref.mesh);
        if (mesh == model.meshes.end()) continue;
        const Placement place{mesh->second, ref, at.world * placed[i]};
        for (size_t g = ref.first_group; g < size_t{ref.first_group} + ref.group_count; ++g)
            add_group(scene, place, mesh->second.groups[g], materials);
    }
}

Scene show_model(const Model& model, const MaterialLibrary& materials, float angle, float aspect) {
    constexpr float kFov = 0.7f;
    Vec3 center;
    float radius = 1;
    model_bounds(model, center, radius);
    // The whole sphere fits the height; a picture taller than wide needs more room.
    const float distance = radius / std::sin(kFov / 2.0f) * 0.95f / std::min(1.0f, aspect);

    Scene scene;
    scene.view = look_at(center + normalize({0.0f, 0.45f, -1.0f}) * distance, center, {0, 1, 0});
    scene.projection = perspective(kFov, aspect, distance * 0.05f, distance + radius * 2.0f);
    scene.to_light = normalize({0.5f, 0.8f, -0.6f});
    scene.background = 0xFF05060Au;
    add_model(scene, model, materials, translation(center) * rotation_y(angle) * translation(center * -1.0f));
    return scene;
}

}  // namespace fl
