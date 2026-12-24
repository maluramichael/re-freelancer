#include "game/lit_draw.h"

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

bool LitDraw::holds(const Draw& draw, const Lighting& lighting, int group) const {
    if (source_ != draw.vertices || color_ != draw.color || !same_place(world_, draw.world)) return false;
    const Vec3 a = lighting.ambient, b = mine_.ambient;
    if (a.x != b.x || a.y != b.y || a.z != b.z) return false;
    size_t at = 0;
    for (const StageLight& light : lighting.lights) {
        if (!light.on || light.group != group) continue;
        if (at == mine_.lights.size() || !(mine_.lights[at] == light)) return false;
        ++at;
    }
    return at == mine_.lights.size();
}

void LitDraw::light(Draw& draw, const Lighting& lighting, int group) {
    if (!holds(draw, lighting, group)) {
        source_ = draw.vertices;
        color_ = draw.color;
        world_ = draw.world;
        mine_.ambient = lighting.ambient;
        mine_.lights.clear();
        for (const StageLight& light : lighting.lights)
            if (light.on && light.group == group) mine_.lights.push_back(light);
        vertices_.assign(draw.vertices, draw.vertices + draw.vertex_count);
        const Vec3 base = rgb(draw.color);
        for (Vertex& vertex : vertices_) {
            const Vec3 point = transform_point(draw.world, vertex.position);
            const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
            vertex.color = argb(times(times(rgb(vertex.color), base), light_at(mine_, point, normal, group)));
        }
    }
    draw.vertices = vertices_.data();
    draw.color = 0xFFFFFFFFu;
    draw.prelit = true;
}

}  // namespace fl
