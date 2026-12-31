#include "game/flight_view.h"

#include <algorithm>
#include <cstdio>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "game/field.h"
#include "render/model_scene.h"
#include "render/world_light.h"

namespace fl {
namespace {

// Cameras.ini asks for 70 degrees across a 4:3 picture; this is the same angle up and down.
constexpr float kFov = 0.966f;
constexpr float kNear = 2, kFar = 800000;
constexpr float kSkySize = 1000;  // the sky is drawn first and leaves no depth, so any size will do
constexpr int kGlowSize = 128;
constexpr float kRockView = 1600;  // further out a rock is a few pixels

Image make_glow() {
    Image glow{kGlowSize, kGlowSize, {}};
    glow.pixels.resize(static_cast<size_t>(kGlowSize) * kGlowSize);
    for (int y = 0; y < kGlowSize; ++y)
        for (int x = 0; x < kGlowSize; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) / kGlowSize * 2 - 1;
            const float dy = (static_cast<float>(y) + 0.5f) / kGlowSize * 2 - 1;
            const float out = std::sqrt(dx * dx + dy * dy);
            const float light = std::max(0.0f, 1 - out);
            const float alpha = out < 0.25f ? 1.0f : light * light * 1.7f;
            glow.pixels[static_cast<size_t>(y) * kGlowSize + x] =
                static_cast<std::uint32_t>(std::min(1.0f, alpha) * 255) << 24 | 0x00FFFFFFu;
        }
    return glow;
}

Mat4 scaled(float factor) {
    Mat4 m;
    m.m[0][0] = m.m[1][1] = m.m[2][2] = factor;
    return m;
}

// Inside a nebula the fog closes in over the first fifth of its depth, and the sky goes with it.
Fog fog_at(const Fields& fields, Vec3 eye) {
    Fog fog;
    for (const Nebula& nebula : fields.nebulae) {
        if (!nebula.region.holds(eye)) continue;
        const float strength = std::max(0.03f, std::min(1.0f, (1 - nebula.region.zone.depth(eye)) * 5));
        fog = {nebula.color, nebula.fog_near, nebula.fog_far / strength, strength};
    }
    return fog;
}

// Is a planet between the two points?
bool hidden(const Space& space, Vec3 from, Vec3 to) {
    const Vec3 way = to - from;
    const Vec3 along = normalize(way);
    for (const Thing& thing : space.sector().things) {
        if (!same_name(thing.type, "PLANET")) continue;
        const float at = dot(thing.object.position - from, along);
        if (at > 0 && at < length(way) && length(from + along * at - thing.object.position) < thing.radius) return true;
    }
    return false;
}

}  // namespace

FlightView::FlightView(const Install& install, const std::string& ship) : install_(install), glow_(make_glow()) {
    const ShipArch arch = find_ship(install, ship);
    ship_ = load_ship_asset(arch);
    bay_ = bay_of(arch, ship_->model);
    try {
        cockpit_ = Cockpit::load(install, arch, ship_->model);
    } catch (const std::exception& error) {
        std::printf("no cockpit: %s\n", error.what());
    }
}

void FlightView::enter(const Sector& sector) {
    load_sky(sector.system);
    body_lights_.clear();
    body_lights_.resize(sector.scenery.bodies.size());
}

// [Background] of the system file: the star spheres.
void FlightView::load_sky(const std::string& system) {
    sky_.clear();
    sky_of_ = system;
    for (const IniSection& section : read_system(install_, system)) {
        if (!same_name(section.name, "Background")) continue;
        for (const char* key : {"basic_stars", "nebulae"}) {
            const std::string model = text_value(section, key);
            if (model.empty()) continue;
            try {
                sky_.push_back(load_asset(install_, {"SKY", model, {}, 0, {}}));
            } catch (const std::exception& error) {
                std::printf("no sky %s: %s\n", model.c_str(), error.what());
            }
        }
    }
}

bool FlightView::project(Vec3 point, float& x, float& y) const {
    const float(&m)[4][4] = to_clip_.m;
    const float w = m[3][0] * point.x + m[3][1] * point.y + m[3][2] * point.z + m[3][3];
    if (w <= kNear) return false;
    const Vec3 clip = transform_point(to_clip_, point);
    x = (clip.x / w + 1) * 0.5f;
    y = (1 - clip.y / w) * 0.5f;
    return true;
}

// ponytail: the glow lies over the cockpit too, like a glare on the canopy.
void FlightView::add_sun(Scene& scene, const Space& space, Vec3 eye) const {
    for (const Thing& thing : space.sector().things) {
        if (!same_name(thing.type, "SUN")) continue;
        float x = 0, y = 0;
        if (!project(thing.object.position, x, y) || hidden(space, eye, thing.object.position)) continue;
        const float distance = std::max(1.0f, length(thing.object.position - eye));
        const float high = std::max(0.08f, std::min(2.0f, 4 * thing.radius / distance));
        const float wide = high / aspect_;
        scene.overlay.push_back({x - wide / 2, y - high / 2, x + wide / 2, y + high / 2, &glow_, 0xFFFFE6B0u});
    }
}

StageCamera watching(Vec3 from, Vec3 ship) {
    StageCamera camera;
    camera.half_width_degrees = 35;  // as every plain camera of the engine (0x0051b2f0)
    camera.world = translation(from);
    if (length(ship - from) > 1) camera.world = translation(from) * heading(ship - from);
    return camera;
}

Vec3 FlightView::eye_of(const Space& space) const {
    const ShipState& ship = space.ship();
    if (inside_) return transform_point(translation(ship.position) * ship.rotation, cockpit_->eye());
    const Vec3 up = transform_direction(ship.rotation, {0, 1, 0});
    return ship.position - forward_of(ship) * space.stats().camera_back + up * space.stats().camera_up;
}

Vec3 FlightView::aim_point(const Space& space, Point pointer, float distance) const {
    const float half = std::tan(kFov / 2);
    const Vec3 ray = normalize({pointer.x * half, -pointer.y * half, -1});
    const Vec3 eye = eye_of(space);
    // The chase camera sits behind the ship: that far more along the ray.
    return eye + transform_direction(space.ship().rotation, ray) * (distance + length(eye - space.ship().position));
}

void FlightView::add_sky(Scene& scene, Vec3 eye) const {
    for (const std::unique_ptr<Asset>& sky : sky_) {
        Vec3 center;
        float radius = 1;
        model_bounds(sky->model, center, radius);
        const size_t first = scene.draws.size();
        add_model(scene, sky->model, sky->materials, translation(eye) * scaled(kSkySize / std::max(1.0f, radius)));
        for (size_t i = first; i < scene.draws.size(); ++i) {
            scene.draws[i].backdrop = true;
            scene.draws[i].two_sided = true;
        }
    }
}

// The bodies of the system, as their parts move now, and the rocks near the eye, each with the light that reaches it.
void FlightView::add_scenery(Scene& scene, const Space& space, Vec3 eye) {
    const Sector& sector = space.sector();
    moving_.update(space);
    const std::vector<Body>& bodies = sector.scenery.bodies;
    for (size_t i = 0; i < bodies.size(); ++i) {
        const Body& body = bodies[i];
        const size_t first = scene.draws.size();
        add_model(scene, body.asset->model, body.asset->materials, {body.world, moving_.pose(sector, i)});
        if (scene.draws.size() == first) continue;
        auto& lighting = body_lights_.at(i);
        if (!lighting)
            lighting =
                lighting_at(sector.scenery.lights, sector.fields.nebulae, place_of(body.asset->model, body.world));
        scene.light_from(first, *lighting);
    }
    for (const PlacedRock& rock : rocks_near(sector, eye, kRockView)) {
        const size_t first = scene.draws.size();
        add_model(scene, rock.kind->asset->model, rock.kind->asset->materials, rock.world);
        if (scene.draws.size() != first)
            scene.light_from(first, lighting_at(sector.scenery.lights, sector.fields.nebulae,
                                                {rock.position, rock.kind->thing.radius}));
    }
}

// The player's ship with its bay door as open as it is, or the cockpit from inside; a film always shows the ship.
void FlightView::add_own_ship(Scene& scene, const Space& space, double bay_door, bool filmed) {
    const Sector& sector = space.sector();
    const ShipState& ship = space.ship();
    const Mat4 hull = translation(ship.position) * ship.rotation;
    ModelPose pose;
    const auto door = ship_->model.motions.find(bay_.motion);
    if (bay_door > 0 && door != ship_->model.motions.end()) pose.motions.push_back({&door->second, bay_door});
    // The player's guns are drawn after show() returns.
    scene.lightings.push_back(lighting_at(sector.scenery.lights, sector.fields.nebulae, {ship.position, kShipRadius}));
    if (inside_ && !filmed) {
        cockpit_->add(scene, hull);
        return;
    }
    add_model(scene, ship_->model, ship_->materials, {hull, pose});
    for (const Attachment& piece : attached_)
        if (!piece.aims) add_attachment(scene, piece, hull);
}

Scene FlightView::show(const Space& space, const FlightCamera& camera, double bay_door) {
    const Sector& sector = space.sector();
    if (!same_name(sky_of_, sector.system)) enter(sector);
    const ShipState& ship = space.ship();
    aspect_ = camera.aspect;

    Scene scene;
    scene.culling = camera.culling;
    const Vec3 up = transform_direction(ship.rotation, {0, 1, 0});
    const Vec3 nose = forward_of(ship);
    const StageCamera* stage = camera.stage;
    const Vec3 eye = stage ? transform_point(stage->world, {}) : eye_of(space);
    scene.view = stage ? inverse_rigid(stage->world) : look_at(eye, eye + nose, up);
    float fov = kFov;
    if (stage) {  // as in the rooms: all of the film's width, bars above and below in a taller picture
        const float shape = std::min(camera.aspect, stage->aspect);
        fov = 2 * std::atan(std::tan(stage->half_width_degrees * 3.14159265f / 180) / shape);
    }
    scene.projection = perspective(fov, camera.aspect, kNear, kFar);
    scene.background = 0xFF02030Au;
    to_clip_ = scene.projection * scene.view;

    add_sky(scene, eye);
    add_scenery(scene, space, eye);
    add_own_ship(scene, space, bay_door, stage != nullptr);
    scene.fog = fog_at(sector.fields, eye);
    if (scene.fog.sky < 0.5f) add_sun(scene, space, stage ? eye : ship.position);
    if (scene.fog.sky > 0) scene.background = scene.fog.color;
    return scene;
}

Scene FlightView::ship_alone(const Space& space, float aspect, Culling culling) {
    const ShipState& ship = space.ship();
    Scene scene;
    scene.culling = culling;
    const Vec3 eye = eye_of(space);
    scene.view = look_at(eye, eye + forward_of(ship), transform_direction(ship.rotation, {0, 1, 0}));
    scene.projection = perspective(kFov, aspect, kNear, kFar);
    scene.lightings = {grey_lighting(transform_direction(ship.rotation, normalize(Vec3{0.3f, 0.7f, 0.6f})), 0.3f)};
    scene.background = 0xFF02030Au;
    const Mat4 hull = translation(ship.position) * ship.rotation;
    if (inside_) {
        cockpit_->add(scene, hull);
        return scene;
    }
    add_model(scene, ship_->model, ship_->materials, hull);
    for (const Attachment& piece : attached_) add_attachment(scene, piece, hull);
    return scene;
}

}  // namespace fl
