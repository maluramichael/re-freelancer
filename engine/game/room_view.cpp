#include "game/room_view.h"

#include <algorithm>
#include <cmath>

#include "core/files.h"
#include "render/model_scene.h"
#include "render/visibility.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180.0f;
constexpr int kShipLights = 3;  // the light group of the ship on its place (freelancer.exe 0x00447120)

RoomSetup prepare_room(const Install& install, const Room& room, std::shared_ptr<EffectLibrary> effects) {
    Stage stage = load_stage(install, room);
    auto assets = std::make_shared<RoomAssets>();
    return {std::move(effects), std::move(assets), std::move(stage)};
}

// The part of the picture a box of the scene covers, in shares of it; no width if none or if it is behind the eye.
Box on_screen(const Mat4& clip, Vec3 low, Vec3 high) {
    float left = 1, right = 0, top = 1, bottom = 0;
    for (int corner = 0; corner < 8; ++corner) {
        const Vec3 p{corner & 1 ? high.x : low.x, corner & 2 ? high.y : low.y, corner & 4 ? high.z : low.z};
        const auto row = [&](int i) {
            return clip.m[i][0] * p.x + clip.m[i][1] * p.y + clip.m[i][2] * p.z + clip.m[i][3];
        };
        const float w = row(3);
        if (w <= 0) return {0, 0, 0, 0};
        const float x = (row(0) / w + 1) / 2, y = (1 - row(1) / w) / 2;
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }
    left = std::max(left, 0.0f);
    top = std::max(top, 0.0f);
    right = std::min(right, 1.0f);
    bottom = std::min(bottom, 1.0f);
    if (right <= left || bottom <= top) return {0, 0, 0, 0};
    return {left, top, right - left, bottom - top};
}

}  // namespace

RoomView::RoomView(const Install& install, const Room& room, const std::vector<Person>& people,
                   std::shared_ptr<EffectLibrary> effects)
    : RoomView(install, room, people, prepare_room(install, room, std::move(effects))) {}

RoomView::RoomView(const Install& install, const Room& room, const std::vector<Person>& people, RoomSetup setup)
    : stage_(std::move(setup.stage)), assets_(std::move(setup.assets)) {
    for (const StageModel& model : stage_.models) {
        auto& asset = models_[model.petal];
        if (!asset) asset = assets_->find(install, model.petal);
        if (!asset) continue;  // some templates of the sets have no model
        const auto motion = asset->model.motions.find(room.animation);
        if (motion != asset->model.motions.end() && motion->second.length > 0)
            movers_.push_back({asset.get(), &motion->second, model.world, built_.draws.size()});
        add_model(built_, asset->model, asset->materials, model.world);
        of_.resize(built_.draws.size(), &model);
    }
    lit_.resize(built_.draws.size());
    const auto berth = stage_.markers.find(room.ship_place);
    if (berth != stage_.markers.end()) berth_ = &berth->second;
    cast_ = std::make_unique<Cast>(install, stage_, people, *assets_);
    SceneRole role;
    role.room_effects = true;
    role.effects = setup.effects ? std::move(setup.effects) : std::make_shared<EffectLibrary>(install);
    for (const std::string& script : room.ambient)  // load_stage has found them all
        ambient_.push_back(std::make_unique<SceneView>(install, stage_, resolve(install.data_dir, script), role));
}

void RoomView::step() {
    for (const auto& script : ambient_) script->step();
}

void RoomView::add_effects(Scene& scene) {
    for (const auto& script : ambient_) script->add(scene);
}

size_t RoomView::particles() const {
    size_t count = 0;
    for (const auto& script : ambient_) count += script->particles();
    return count;
}

void RoomView::seat(const Install& install, const std::vector<Guest>& guests) {
    std::vector<Person> people;
    people.reserve(guests.size());
    for (const Guest& guest : guests) people.push_back(guest.person);
    crowd_ = std::make_unique<Cast>(install, stage_, people, *assets_);
    guests_ = guests;
    boxes_.assign(guests.size(), {0, 0, 0, 0});
}

void RoomView::add_ship(Scene& scene, const Lighting& lighting) {
    if (!ship_ || !berth_) return;
    const size_t first = scene.draws.size();
    add_own_ship(scene, *ship_, *berth_);
    ship_lit_.resize(scene.draws.size() - first);
    LitBy by;
    by.group = kShipLights;
    for (size_t i = 0; i < ship_lit_.size(); ++i) ship_lit_[i].light(scene.draws[first + i], lighting, by);
}

Scene RoomView::scene(float aspect, double seconds, SceneView* film, Culling culling) {
    Scene scene = built_;
    scene.culling = culling;
    for (const Mover& mover : movers_) {
        Scene moved;
        add_model(moved, mover.asset->model, mover.asset->materials,
                  {mover.world, {{{mover.motion, std::fmod(seconds, mover.motion->length)}}, {}}});
        for (size_t i = 0; i < moved.draws.size(); ++i) scene.draws[mover.first + i].world = moved.draws[i].world;
    }
    StageCamera camera = film && film->run().camera() ? film->run().lens() : stage_.camera;
    // The cameras of the films see less far than the sky of the sets is away, and in the original it is there.
    camera.far_plane = std::max(camera.far_plane, stage_.camera.far_plane);
    // The room keeps the height of its set camera as the window widens. A film uses its own lens and framing.
    const float shape = film ? std::min(aspect, camera.aspect) : camera.aspect;
    const float half_height = std::atan(std::tan(camera.half_width_degrees * kDegrees) / shape);
    scene.view = inverse_rigid(camera.world);
    scene.projection = perspective(half_height * 2, aspect, camera.near_plane, camera.far_plane);
    scene.fog = {argb(stage_.fog.color), stage_.fog.from, stage_.fog.to, 0};
    // A film switches the lights of the room, but its ambient is only for what belongs to its own script.
    Lighting lighting = film ? film->run().lighting() : stage_;
    lighting.ambient = stage_.ambient;
    size_t visible = 0;
    for (size_t i = 0; i < lit_.size(); ++i) {
        Draw draw = scene.draws[i];
        if (!in_view(scene, draw.bounds, draw.world)) continue;
        // ponytail: a part that moves keeps the light of its place at rest
        const Mat4 now = draw.world;
        draw.world = built_.draws[i].world;
        lit_[i].light(draw, lighting, of_[i]->lit);
        draw.world = now;
        scene.draws[visible++] = draw;
    }
    scene.draws.resize(visible);
    if (!film || !film->has_ship()) add_ship(scene, lighting);
    cast_->add(scene, seconds, lighting, film);
    if (crowd_) {
        crowd_->add(scene, seconds, lighting, film);
        const Mat4 clip = clip_matrix(scene.projection, scene.view, Mat4{});
        for (size_t i = 0; i < boxes_.size(); ++i) {
            Vec3 low, high;
            boxes_[i] = crowd_->bounds(i, low, high) ? on_screen(clip, low, high) : Box{0, 0, 0, 0};
        }
    }
    if (film) film->add(scene);
    return scene;
}

}  // namespace fl
