#include "render/system_scene.h"

#include <algorithm>
#include <stdexcept>

#include "core/text.h"
#include "render/model_scene.h"
#include "render/world_light.h"

namespace fl {
namespace {

struct Ball {
    Vec3 center;
    float radius = 1;
};

Ball ball_of(const Body& body) {
    Ball ball;
    model_bounds(body.asset->model, ball.center, ball.radius);
    ball.center = transform_point(body.world, ball.center);
    return ball;
}

// Direction from the focus to the nearest other body, so that it is seen next to or in front of the focus.
Vec3 towards_neighbour(const Scenery& scenery, size_t focus, Vec3 from) {
    Vec3 best{0, 0, 1};
    float nearest = 1e30f;
    for (size_t i = 0; i < scenery.bodies.size(); ++i) {
        if (i == focus) continue;
        const Vec3 to = ball_of(scenery.bodies[i]).center - from;
        if (length(to) > 1 && length(to) < nearest) {
            nearest = length(to);
            best = normalize(to);
        }
    }
    return best;
}

}  // namespace

size_t focus_body(const Scenery& scenery, const std::string& nickname) {
    size_t best = 0;
    float largest = 0;
    for (size_t i = 0; i < scenery.bodies.size(); ++i) {
        const Body& body = scenery.bodies[i];
        if (!nickname.empty() && same_name(body.nickname, nickname)) return i;
        if (same_name(body.type, "PLANET") && ball_of(body).radius > largest) {
            largest = ball_of(body).radius;
            best = i;
        }
    }
    if (scenery.bodies.empty() || !nickname.empty()) throw std::runtime_error("no such object: " + nickname);
    return best;
}

Scene show_system(const Scenery& scenery, size_t focus, float angle, float aspect) {
    constexpr float kFov = 0.7f;
    const Ball ball = ball_of(scenery.bodies.at(focus));
    const Vec3 to_sun = length(ball.center) > 1 ? normalize(ball.center * -1.0f) : normalize({0.5f, 0.8f, -0.6f});
    const Vec3 side = towards_neighbour(scenery, focus, ball.center);
    const Vec3 direction = normalize(side * 0.8f + to_sun + Vec3{0, 0.3f, 0});
    const float distance = ball.radius * 3.6f / std::min(1.0f, aspect);

    Scene scene;
    const Vec3 eye = ball.center + transform_direction(rotation_y(angle), direction) * distance;
    scene.view = look_at(eye, ball.center, {0, 1, 0});
    scene.projection = perspective(kFov, aspect, distance * 0.02f, distance + 500000.0f);
    scene.background = 0xFF05060Au;
    for (const Body& body : scenery.bodies) {
        const size_t first = scene.draws.size();
        add_model(scene, body.asset->model, body.asset->materials, body.world);
        if (scene.draws.size() != first)
            scene.light_from(first, lighting_at(scenery.lights, {}, place_of(body.asset->model, body.world)));
    }
    return scene;
}

}  // namespace fl
