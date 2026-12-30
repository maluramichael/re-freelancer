#include "render/card_frame.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace fl {
namespace {

void put_color(float (&out)[4], std::uint32_t argb) {
    constexpr int kShifts[4] = {16, 8, 0, 24};
    for (int i = 0; i < 4; ++i) out[i] = static_cast<float>((argb >> kShifts[i]) & 255u);
}

void put_vector(float (&out)[4], Vec3 value, float last) {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
    out[3] = last;
}

void put_lighting(DrawParams& p, const SceneLighting& lighting) {
    put_vector(p.ambient, in_8_bit(lighting.ambient), static_cast<float>(lighting.count));
    for (size_t i = 0; i < lighting.count; ++i) {
        const SceneLight& light = lighting.lights[i];
        put_vector(p.light_at[i], light.at, light.point ? 1.0f : 0.0f);
        put_vector(p.light_color[i], light.color, light.range);
        put_vector(p.light_fading[i], light.fading, 0);
    }
}

}  // namespace

bool drawable(const Draw& draw) {
    return draw.index_count >= 3 && draw.vertex_count > 0;
}

DrawParams params_of(const Draw& draw, const Scene& scene, PictureSize size, Loaded loaded) {
    DrawParams p{};
    const Mat4 clip = clip_matrix(scene.projection, scene.view, draw.world);
    std::memcpy(p.clip, clip.m, sizeof(p.clip));
    std::memcpy(p.world, draw.world.m, sizeof(p.world));
    put_lighting(p, scene.lightings.at(draw.light));
    put_color(p.color, draw.color);
    put_color(p.glow, draw.glow);
    p.glow[3] = loaded.glow ? 1.0f : 0.0f;
    put_color(p.fog_color, scene.fog.color);
    p.size[0] = static_cast<float>(size.width);
    p.size[1] = static_cast<float>(size.height);
    p.size[2] = scene.fog.sky;
    p.fog[0] = scene.fog.from;
    p.fog[1] = scene.fog.to;
    p.fog[2] = static_cast<float>(opacity_level(draw.opacity));
    p.flags[0] = loaded.texture;
    p.flags[1] = draw.backdrop || draw.prelit;
    p.flags[2] = !draw.backdrop && !draw.front && scene.fog.to > scene.fog.from;
    p.flags[3] = static_cast<std::uint32_t>(draw.blend);
    return p;
}

bool place(const Quad& quad, PictureSize size, bool textured, QuadParams& p) {
    const float w = static_cast<float>(size.width), h = static_cast<float>(size.height);
    const float edges[4] = {quad.left * w, quad.top * h, quad.right * w, quad.bottom * h};
    if (edges[2] <= edges[0] || edges[3] <= edges[1]) return false;
    for (int i = 0; i < 4; ++i) {
        p.edges[i] = edges[i];
        p.whole[i] = std::clamp(std::ceil(edges[i] - 0.5f), 0.0f, i % 2 ? h : w);
    }
    put_color(p.color, quad.color);
    p.size[0] = w;
    p.size[1] = h;
    p.size[2] = textured ? 1.0f : 0.0f;
    return p.whole[2] > p.whole[0] && p.whole[3] > p.whole[1];
}

void FrameData::add(const void* data, size_t bytes) {
    const auto* begin = static_cast<const std::uint8_t*>(data);
    if (bytes) ranges_.push_back({begin, begin + bytes, 0});
}

size_t FrameData::arrange(size_t alignment) {
    std::sort(ranges_.begin(), ranges_.end(), [](const Range& a, const Range& b) { return a.begin < b.begin; });
    std::vector<Range> joined;
    for (const Range& range : ranges_) {
        if (!joined.empty() && range.begin < joined.back().end)
            joined.back().end = std::max(joined.back().end, range.end);
        else
            joined.push_back(range);
    }
    ranges_.swap(joined);
    size_t size = 0;
    for (Range& range : ranges_) {
        range.offset = size;
        size += (static_cast<size_t>(range.end - range.begin) + alignment - 1) / alignment * alignment;
    }
    return size;
}

void FrameData::copy_to(void* buffer) const {
    for (const Range& range : ranges_)
        std::memcpy(static_cast<std::uint8_t*>(buffer) + range.offset, range.begin,
                    static_cast<size_t>(range.end - range.begin));
}

size_t FrameData::offset_of(const void* data) const {
    const auto* at = static_cast<const std::uint8_t*>(data);
    const auto after = std::upper_bound(ranges_.begin(), ranges_.end(), at,
                                        [](const std::uint8_t* p, const Range& range) { return p < range.begin; });
    const Range& range = *(after - 1);
    return range.offset + static_cast<size_t>(at - range.begin);
}

}  // namespace fl
