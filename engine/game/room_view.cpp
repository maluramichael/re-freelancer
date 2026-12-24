#include "game/room_view.h"

#include <algorithm>
#include <cmath>

#include "render/model_scene.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180.0f;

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
        groups_.resize(built_.draws.size(), model.group);
    }
    lit_.resize(built_.draws.size());
    cast_ = std::make_unique<Cast>(install, stage_, people);
}

Scene RoomView::scene(float aspect, double seconds, SceneView* film) {
    Scene scene = built_;
    for (const Mover& mover : movers_) {
        Scene moved;
        add_model(moved, mover.asset->model, mover.asset->materials,
                  {mover.world, {{{mover.motion, std::fmod(seconds, mover.motion->length)}}, {}}});
        for (size_t i = 0; i < moved.draws.size(); ++i) scene.draws[mover.first + i].world = moved.draws[i].world;
    }
    StageCamera camera = film && film->run().camera() ? film->run().lens() : stage_.camera;
    // The cameras of the films see less far than the sky of the sets is away, and in the original it is there.
    camera.far_plane = std::max(camera.far_plane, stage_.camera.far_plane);
    // The angle is half the width the camera sees at its own shape; the height stays, a narrower window shows less. A
    // film keeps its shape there: all of its width, with bars above and below.
    const float shape = film ? std::min(aspect, camera.aspect) : camera.aspect;
    const float half_height = std::atan(std::tan(camera.half_width_degrees * kDegrees) / shape);
    scene.view = inverse_rigid(camera.world);
    scene.projection = perspective(half_height * 2, aspect, camera.near_plane, camera.far_plane);
    scene.fog = {argb(stage_.fog.color), stage_.fog.from, stage_.fog.to, 0};
    const Lighting& lighting = film ? film->run().lighting() : stage_;
    for (size_t i = 0; i < lit_.size(); ++i) {
        Draw& draw = scene.draws[i];
        // ponytail: a part that moves keeps the light of its place at rest
        const Mat4 now = draw.world;
        draw.world = built_.draws[i].world;
        lit_[i].light(draw, lighting, groups_[i]);
        draw.world = now;
    }
    cast_->add(scene, seconds, lighting, film);
    if (film) film->add(scene);
    return scene;
}

}  // namespace fl
