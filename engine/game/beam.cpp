#include "game/beam.h"

#include <algorithm>

namespace fl {
namespace {

// One cross-section of a ribbon: how far behind the head, how wide, which colour.
struct Section {
    float back, width;
    std::uint32_t color;
};

std::uint32_t scaled(std::uint32_t color, float factor) {
    const auto channel = [&](int shift) {
        const float value = static_cast<float>((color >> shift) & 255u) * factor;
        return static_cast<std::uint32_t>(std::max(0.0f, std::min(255.0f, value)));
    };
    return 0xFF000000u | channel(16) << 16 | channel(8) << 8 | channel(0);
}

// The ribbon (the file's trail texture, so `trail_brightness`) runs from a point at the head, widens to `width` at the
// end of the tip, holds it along the core (a bolt only) and thins into the tail, which goes over to its own colour and
// fades to nothing: added to the picture, black is invisible.
std::vector<Section> ribbon(const BeamStyle& style, float width, std::uint32_t color, std::uint32_t tail) {
    const float tip = style.tip_length, core = tip + style.core_length, end = core + style.tail_length;
    const std::uint32_t head = scaled(color, style.trail_brightness);
    std::vector<Section> sections{{0, 0, head}, {tip, width, head}};
    if (style.bolt) sections.push_back({core, width, head});
    sections.push_back({core + style.tail_length * 0.35f, width * 0.7f, scaled(tail, style.trail_brightness * 0.6f)});
    sections.push_back({end, width * 0.4f, scaled(tail, 0)});
    return sections;
}

struct Frame {
    Vec3 head, back, side;
};

void add_ribbon(std::vector<Vertex>& out, const std::vector<Section>& sections, const Frame& frame) {
    const auto& [head, back, side] = frame;
    for (size_t i = 0; i + 1 < sections.size(); ++i) {
        const Section& a = sections[i];
        const Section& b = sections[i + 1];
        const Vec3 at_a = head + back * a.back, at_b = head + back * b.back;
        const Vec3 half_a = side * (a.width * 0.5f), half_b = side * (b.width * 0.5f);
        out.push_back({at_a - half_a, {0, 1, 0}, a.color, 0, 0});
        out.push_back({at_a + half_a, {0, 1, 0}, a.color, 0, 0});
        out.push_back({at_b - half_b, {0, 1, 0}, b.color, 0, 0});
        out.push_back({at_b + half_b, {0, 1, 0}, b.color, 0, 0});
    }
}

}  // namespace

float beam_length(const BeamStyle& style) {
    return style.tip_length + style.core_length + style.tail_length;
}

std::vector<Vertex> beam_vertices(const BeamStyle& style, Vec3 head, Vec3 direction, Vec3 eye) {
    const Vec3 back = normalize(direction) * -1.0f;
    Vec3 side = cross(back, eye - head);
    side = length(side) > 1e-4f ? normalize(side) : normalize(cross(back, Vec3{0, 1, 0}));
    std::vector<Vertex> out;
    add_ribbon(out, ribbon(style, style.head_width, style.outer, style.tail), {head, back, side});
    add_ribbon(out, ribbon(style, style.core_width, style.core, style.tail), {head, back, side});
    // The head (the file's head texture, so `head_brightness`) is a diamond in the plane of the ribbons; 0 hides it.
    if (style.head_brightness > 0) {
        const Vec3 up = back * (style.head_width * 0.75f);
        const Vec3 wide = side * (style.head_width * 0.75f);
        const std::uint32_t glow = scaled(style.tip, style.head_brightness);
        for (const Vec3 corner : {head - wide, head + up, head - up, head + wide})
            out.push_back({corner, {0, 1, 0}, glow, 0, 0});
    }
    if (style.bolt && style.sec_core_width > 0)
        add_ribbon(out, ribbon(style, style.sec_core_width, style.sec_core, style.tail), {head, back, side});
    return out;
}

const std::uint16_t* beam_indices() {
    static const std::vector<std::uint16_t> indices = [] {
        std::vector<std::uint16_t> all;
        for (size_t quad = 0; quad < kBeamQuads; ++quad)
            for (const int corner : {0, 2, 1, 1, 2, 3}) all.push_back(static_cast<std::uint16_t>(quad * 4 + corner));
        return all;
    }();
    return indices.data();
}

}  // namespace fl
