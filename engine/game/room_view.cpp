#include "game/room_view.h"

#include <algorithm>
#include <cmath>

#include "render/model_scene.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180.0f;

std::uint32_t argb(Vec3 colour) {
    const auto channel = [](float value) { return static_cast<std::uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255); };
    return 0xFF000000u | channel(colour.x) << 16 | channel(colour.y) << 8 | channel(colour.z);
}

Vec3 rgb(std::uint32_t colour) {
    return Vec3{static_cast<float>(colour >> 16 & 255u), static_cast<float>(colour >> 8 & 255u),
                static_cast<float>(colour & 255u)} *
           (1.0f / 255.0f);
}

Vec3 times(Vec3 a, Vec3 b) {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

}  // namespace

RoomView::RoomView(const Install& install, const Room& room, const std::vector<Person>& people)
    : stage_(load_stage(install, room)) {
    const std::map<std::string, std::string> petals = load_petals(install);
    for (const StageModel& model : stage_.models) {
        const auto petal = petals.find(model.petal);
        if (petal == petals.end()) continue;  // some templates of the sets have no model
        std::unique_ptr<Asset>& asset = assets_[model.petal];
        if (!asset) {
            Archetype archetype;
            archetype.model = petal->second;
            asset = load_asset(install, archetype);
        }
        const auto motion = asset->model.motions.find(room.animation);
        if (motion != asset->model.motions.end() && motion->second.length > 0)
            movers_.push_back({asset.get(), &motion->second, model.world, built_.draws.size()});
        add_model(built_, asset->model, asset->materials, model.world);
    }
    bake();
    cast_ = std::make_unique<Cast>(install, stage_, people);
}

// Light is worked out once: each vertex gets its colour times what reaches it.
// ponytail: a part that moves keeps the light of its place at rest.
void RoomView::bake() {
    lit_.resize(built_.draws.size());
    for (size_t i = 0; i < built_.draws.size(); ++i) {
        Draw& draw = built_.draws[i];
        lit_[i].assign(draw.vertices, draw.vertices + draw.vertex_count);
        const Vec3 base = rgb(draw.color);
        for (Vertex& vertex : lit_[i]) {
            const Vec3 point = transform_point(draw.world, vertex.position);
            const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
            vertex.color = argb(times(times(rgb(vertex.color), base), light_at(stage_, point, normal)));
        }
        draw.vertices = lit_[i].data();
        draw.color = 0xFFFFFFFFu;
        draw.prelit = true;
    }
}

Scene RoomView::scene(float aspect, double seconds) {
    Scene scene = built_;
    for (const Mover& mover : movers_) {
        Scene moved;
        add_model(moved, mover.asset->model, mover.asset->materials,
                  {mover.world, {{{mover.motion, std::fmod(seconds, mover.motion->length)}}, {}}});
        for (size_t i = 0; i < moved.draws.size(); ++i) scene.draws[mover.first + i].world = moved.draws[i].world;
    }
    const StageCamera& camera = stage_.camera;
    // The angle is half the width the camera sees at its own shape; the height stays, a narrower window shows less.
    const float half_height = std::atan(std::tan(camera.half_width_degrees * kDegrees) / camera.aspect);
    scene.view = inverse_rigid(camera.world);
    scene.projection = perspective(half_height * 2, aspect, camera.near_plane, camera.far_plane);
    scene.fog = {argb(stage_.fog.color), stage_.fog.from, stage_.fog.to, 0};
    cast_->add(scene, seconds);
    return scene;
}

}  // namespace fl
