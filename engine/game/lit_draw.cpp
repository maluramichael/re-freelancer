#include "game/lit_draw.h"

#include <utility>

namespace fl {
namespace {

Vec3 rgb(std::uint32_t colour) {
    return Vec3{static_cast<float>(colour >> 16 & 255u), static_cast<float>(colour >> 8 & 255u),
                static_cast<float>(colour & 255u)} *
           (1.0f / 255.0f);
}

Vec3 times(Vec3 a, Vec3 b) {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

bool same_place(const Mat4& a, const Mat4& b) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 4; ++j)
            if (a.m[i][j] != b.m[i][j]) return false;
    return true;
}

}  // namespace

bool LitDraw::holds(const Draw& draw, const Lighting& lighting) const {
    if (source_ != draw.vertices || vertices_.size() != draw.vertex_count || color_ != draw.color ||
        glow_ != draw.glow || !same_place(world_, draw.world))
        return false;
    const Vec3 a = lighting.ambient, b = mine_.ambient;
    return a.x == b.x && a.y == b.y && a.z == b.z && lighting.lights == mine_.lights;
}

void LitDraw::light(Draw& draw, const Lighting& lighting, LitBy by) {
    Lighting reaching;
    if (by.ambient) reaching.ambient = lighting.ambient;
    for (const StageLight& light : lighting.lights)
        if (by.lights && light.on && light.group == by.group) reaching.lights.push_back(light);
    if (!holds(draw, reaching)) {
        source_ = draw.vertices;
        color_ = draw.color;
        glow_ = draw.glow;
        world_ = draw.world;
        mine_ = std::move(reaching);
        vertices_.assign(draw.vertices, draw.vertices + draw.vertex_count);
        const Vec3 base = rgb(draw.color), glow = rgb(draw.glow);
        for (Vertex& vertex : vertices_) {
            const Vec3 point = transform_point(draw.world, vertex.position);
            const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
            vertex.color = argb(times(times(rgb(vertex.color), base), light_at(mine_, point, normal, by)) + glow);
        }
    }
    draw.vertices = vertices_.data();
    draw.color = 0xFFFFFFFFu;
    draw.prelit = true;
}

}  // namespace fl
