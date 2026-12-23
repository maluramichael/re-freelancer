#include "game/jump_tunnel.h"

#include <algorithm>
#include <cmath>

namespace fl {
namespace {

constexpr float kTurnAround = 6.2831853f;
constexpr float kBehind = 300;  // the tube starts this far behind the ship, out of the camera's sight
constexpr float kWave = 1500;   // metres between two bulges

std::uint32_t argb(Vec3 color) {
    const auto byte = [](float v) { return static_cast<std::uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); };
    return 0xFF000000u | byte(color.x) << 16 | byte(color.y) << 8 | byte(color.z);
}

}  // namespace

void JumpTunnel::add(Scene& scene, const GateTunnel& tunnel, const Mat4& hull, double time) {
    const int rings = std::clamp(tunnel.rings, 4, 200), sides = std::clamp(tunnel.sides, 6, 32);
    // Speeds up evenly and then stays: the way flown is the integral of that.
    const float t = static_cast<float>(time), up = std::max(0.1f, tunnel.speed_up);
    const float flown = tunnel.max_speed * tunnel.length * (t < up ? t * t / (2 * up) : t - up / 2);
    const float twist = tunnel.turn * t * kTurnAround / 360;
    vertices_.clear();
    indices_.clear();
    for (int ring = 0; ring <= rings; ++ring) {
        const float along = tunnel.length * static_cast<float>(ring) / static_cast<float>(rings) - kBehind;
        const float wave = 0.5f + 0.5f * std::sin((along + flown) * kTurnAround / kWave);
        const float radius = tunnel.min_radius + (tunnel.max_radius - tunnel.min_radius) * wave;
        for (int side = 0; side <= sides; ++side) {
            const float angle = kTurnAround * static_cast<float>(side) / static_cast<float>(sides) + twist;
            Vertex vertex;
            vertex.position = {std::cos(angle) * radius, std::sin(angle) * radius, -along};
            vertex.normal = {0, 0, 1};
            // Streaks of the two colours along the tube, which the ship flies past.
            const float streak = 0.5f + 0.5f * std::sin(static_cast<float>(side % sides) * 2.4f +
                                                        (along + flown) * kTurnAround / (kWave * 0.37f));
            vertex.color = argb(tunnel.min_rgb + (tunnel.max_rgb - tunnel.min_rgb) * streak);
            vertices_.push_back(vertex);
        }
    }
    for (int ring = 0; ring < rings; ++ring)
        for (int side = 0; side < sides; ++side) {
            const int a = ring * (sides + 1) + side, b = a + sides + 1;
            for (const int index : {a, b, a + 1, a + 1, b, b + 1})
                indices_.push_back(static_cast<std::uint16_t>(index));
        }
    Draw draw;
    draw.vertices = vertices_.data();
    draw.vertex_count = vertices_.size();
    draw.indices = indices_.data();
    draw.index_count = indices_.size();
    draw.two_sided = true;
    draw.prelit = true;
    draw.world = hull;
    scene.draws.push_back(draw);
}

}  // namespace fl
