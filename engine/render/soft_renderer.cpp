// Perspective correct triangle rasterizer with a depth buffer. It does what the Direct3D 9 renderer gets from the card
// (docs/architecture.md, "Two renderers"): corners on a grid of 1/256 pixel, pixel centres at one half, light per
// vertex, bilinear textures that repeat, and a pixel that is rounded to 8 bit once, at its end.
#include "render/soft_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace fl {
namespace {

struct Corner {
    float x = 0, y = 0;  // pixels
    float z = 0;         // depth 0..1
    float inverse_w = 0;
    float u = 0, v = 0;                             // both divided by w
    float red = 1, green = 1, blue = 1, alpha = 1;  // of the vertex or of its light, divided by w
};

struct Target {
    Image image;
    std::vector<float> depth;
    Fog fog;
};

int wrap(int value, int size) {
    const int rest = value % size;
    return rest < 0 ? rest + size : rest;
}

using Colour = std::array<float, 4>;  // blue, green, red, alpha; 0..255

std::uint32_t packed(const Colour& colour) {
    std::uint32_t out = 0;
    for (int i = 0; i < 4; ++i) {
        const float up = colour[i] + 0.5f;  // never negative: cutting it rounds, without a call to lround
        out |= static_cast<std::uint32_t>(up) << (8 * i);
    }
    return out;
}

float channel(std::uint32_t colour, int i) {
    return static_cast<float>((colour >> (8 * i)) & 255u);
}

Colour sample(const Image& texture, float u, float v) {
    const float x = (u - std::floor(u)) * static_cast<float>(texture.width) - 0.5f;
    const float y = (v - std::floor(v)) * static_cast<float>(texture.height) - 0.5f;
    const int left = static_cast<int>(std::floor(x)), top = static_cast<int>(std::floor(y));
    // the card weighs the four texels in steps of 1/256
    const float fx = std::floor((x - static_cast<float>(left)) * 256 + 0.5f) / 256;
    const float fy = std::floor((y - static_cast<float>(top)) * 256 + 0.5f) / 256;
    const int x0 = wrap(left, texture.width), x1 = wrap(left + 1, texture.width);
    const size_t y0 = static_cast<size_t>(wrap(top, texture.height)) * texture.width;
    const size_t y1 = static_cast<size_t>(wrap(top + 1, texture.height)) * texture.width;
    Colour out{};
    for (int i = 0; i < 4; ++i) {
        const float upper = channel(texture.pixels[y0 + x0], i) * (1 - fx) + channel(texture.pixels[y0 + x1], i) * fx;
        const float lower = channel(texture.pixels[y1 + x0], i) * (1 - fx) + channel(texture.pixels[y1 + x1], i) * fx;
        out[i] = upper * (1 - fy) + lower * fy;
    }
    return out;
}

// A backdrop pixel: the colour over or added to what is there, as much as `alpha` (0..255) says.
std::uint32_t mixed(std::uint32_t under, std::uint32_t colour, std::uint32_t alpha, Blend blend) {
    if (blend == Blend::None) return colour;
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const std::uint32_t top = (colour >> shift) & 255u, below = (under >> shift) & 255u;
        const std::uint32_t value =
            blend == Blend::Add ? std::min(255u, below + top) : (top * alpha + below * (255 - alpha) + 127) / 255;
        out |= value << shift;
    }
    return out;
}

// Where a pixel lies inside its triangle: the weights of the three corners, which add up to one.
struct Spot {
    const Corner (&corner)[3];
    float weight[3];
    float mix(float Corner::* field) const {
        return weight[0] * corner[0].*field + weight[1] * corner[1].*field + weight[2] * corner[2].*field;
    }
};

// In the order of Direct3D 9: texture times colour, the texture that glows, then fog, then over what is there.
void paint(Target& target, const Draw& draw, const Spot& spot, size_t index) {
    const float z = spot.mix(&Corner::z);
    if (z >= target.depth[index] || z < 0) return;
    const float distance = 1.0f / spot.mix(&Corner::inverse_w);
    const auto value = [&](float Corner::* field) { return spot.mix(field) * distance; };
    const auto part = [&](float Corner::* field) { return std::clamp(value(field), 0.0f, 1.0f); };
    Colour colour =
        draw.texture ? sample(*draw.texture, value(&Corner::u), value(&Corner::v)) : Colour{255, 255, 255, 255};
    const bool unlit = draw.backdrop || draw.prelit;
    const Colour glow = draw.glow_texture && !draw.backdrop
                            ? sample(*draw.glow_texture, value(&Corner::u), value(&Corner::v))
                            : Colour{};
    const Fog& fog = target.fog;
    float share = 0;  // of the fog colour
    // distance is that along the view, as Direct3D's vertex fog has it
    if (!draw.backdrop && !draw.front && fog.to > fog.from) share = (distance - fog.from) / (fog.to - fog.from);
    if (draw.backdrop) share = fog.sky;  // fog swallows the sky: what is added fades to nothing
    share = std::clamp(share, 0.0f, 1.0f);
    constexpr float Corner::* kChannels[3] = {&Corner::blue, &Corner::green, &Corner::red};
    for (int i = 0; i < 3; ++i) {
        if (unlit) colour[i] = colour[i] * channel(draw.color, i) / 255.0f;  // the light of a corner holds it already
        const float lit = std::min(colour[i] * part(kChannels[i]) + glow[i], 255.0f);
        const float away = draw.backdrop && draw.blend == Blend::Add ? 0.0f : channel(fog.color, i);
        colour[i] = lit + (away - lit) * share;
    }
    std::uint32_t& pixel = target.image.pixels[index];
    if (!draw.backdrop) {
        target.depth[index] = z;
        colour[3] = 255;
        const std::uint32_t seen = packed(colour), alpha = opacity_level(draw.opacity);
        pixel = alpha < 255 ? 0xFF000000u | mixed(pixel, seen, alpha, Blend::Alpha) : seen;
        return;
    }
    colour[3] *= part(&Corner::alpha);
    // the card blends what it has already rounded to 8 bit
    const std::uint32_t seen = packed(colour);
    pixel = 0xFF000000u | mixed(pixel, seen, seen >> 24, draw.blend);
}

// Exact in double: the corners lie on the grid of 1/256 pixel.
double edge(const Corner& a, const Corner& b, float x, float y) {
    return (static_cast<double>(b.x) - a.x) * (static_cast<double>(y) - a.y) -
           (static_cast<double>(b.y) - a.y) * (static_cast<double>(x) - a.x);
}

// Pixels exactly on an edge belong to the triangle only for top and left edges (positive area).
bool top_left(const Corner& a, const Corner& b) {
    return (a.y == b.y && b.x > a.x) || b.y < a.y;
}

void fill(Target& target, const Draw& draw, const Corner (&c)[3], double area) {
    const int width = target.image.width, height = target.image.height;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({c[0].x, c[1].x, c[2].x}))));
    const int max_x = std::min(width - 1, static_cast<int>(std::ceil(std::max({c[0].x, c[1].x, c[2].x}))));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min({c[0].y, c[1].y, c[2].y}))));
    const int max_y = std::min(height - 1, static_cast<int>(std::ceil(std::max({c[0].y, c[1].y, c[2].y}))));
    const bool keep[3] = {top_left(c[1], c[2]), top_left(c[2], c[0]), top_left(c[0], c[1])};
    const double scale = 1.0 / area;

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const double w[3] = {edge(c[1], c[2], px, py), edge(c[2], c[0], px, py), edge(c[0], c[1], px, py)};
            if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
            if ((w[0] == 0 && !keep[0]) || (w[1] == 0 && !keep[1]) || (w[2] == 0 && !keep[2])) continue;
            const Spot spot{
                c,
                {static_cast<float>(w[0] * scale), static_cast<float>(w[1] * scale), static_cast<float>(w[2] * scale)}};
            paint(target, draw, spot, static_cast<size_t>(y) * width + x);
        }
    }
}

// A vertex in clip space, where a triangle can still be cut at the near plane.
struct ClipVertex {
    float x = 0, y = 0, z = 0, w = 1;
    float u = 0, v = 0;
    Colour color{};  // 0..1: of the vertex, or the light times the colour of the draw
};

struct Projector {
    const Scene& scene;
    Mat4 to_clip;
    int width = 0, height = 0;

    ClipVertex clip(const Draw& draw, const Vertex& vertex) const {
        const Vec3 p = vertex.position;
        const float(&m)[4][4] = to_clip.m;
        const Vec3 moved = transform_point(to_clip, p);
        const float w = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
        ClipVertex out{moved.x, moved.y, moved.z, w, vertex.u, vertex.v, {}};
        for (int i = 0; i < 4; ++i) out.color[i] = channel(vertex.color, i) / 255.0f;
        if (draw.backdrop || draw.prelit) return out;
        const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
        // Direct3D 9 takes the ambient light as a colour, so in 8 bit
        const float ambient = std::round(scene.ambient * 255.0f) / 255.0f;
        const float lit = std::min(1.0f, ambient + (1 - scene.ambient) * std::max(0.0f, dot(normal, scene.to_light)));
        for (int i = 0; i < 3; ++i)
            out.color[i] = std::min(1.0f, channel(draw.color, i) / 255.0f * lit + channel(draw.glow, i) / 255.0f);
        return out;
    }

    Corner corner(const ClipVertex& v) const {
        Corner out;
        out.inverse_w = 1.0f / v.w;
        out.x = (v.x * out.inverse_w + 1) * 0.5f * static_cast<float>(width);
        out.y = (1 - v.y * out.inverse_w) * 0.5f * static_cast<float>(height);
        // the card keeps 8 bit behind the point
        out.x = std::floor(out.x * 256 + 0.5f) / 256;
        out.y = std::floor(out.y * 256 + 0.5f) / 256;
        out.z = v.z * out.inverse_w;
        out.u = v.u * out.inverse_w;
        out.v = v.v * out.inverse_w;
        out.blue = v.color[0] * out.inverse_w;
        out.green = v.color[1] * out.inverse_w;
        out.red = v.color[2] * out.inverse_w;
        out.alpha = v.color[3] * out.inverse_w;
        return out;
    }
};

ClipVertex between(const ClipVertex& a, const ClipVertex& b, float share) {
    const auto mix = [share](float from, float to) { return from + (to - from) * share; };
    Colour color{};
    for (int i = 0; i < 4; ++i) color[i] = mix(a.color[i], b.color[i]);
    return {mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z), mix(a.w, b.w), mix(a.u, b.u), mix(a.v, b.v), color};
}

// The part of a triangle in front of the near plane (z >= 0): nothing, three or four corners.
int cut_near(const ClipVertex (&in)[3], ClipVertex (&out)[4]) {
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const ClipVertex &from = in[i], &to = in[(i + 1) % 3];
        if (from.z >= 0) out[count++] = from;
        if ((from.z >= 0) != (to.z >= 0)) out[count++] = between(from, to, from.z / (from.z - to.z));
    }
    return count;
}

void render_triangle(Target& target, const Draw& draw, Corner (&corner)[3]) {
    double area = edge(corner[0], corner[1], corner[2].x, corner[2].y);
    // Counter-clockwise on screen (y down) has a negative area.
    if (area == 0 || (area > 0 && !draw.two_sided)) return;
    if (area < 0) {
        std::swap(corner[1], corner[2]);
        area = -area;
    }
    fill(target, draw, corner, area);
}

void render_draw(Target& target, Projector& projector, const Draw& draw) {
    projector.to_clip = clip_matrix(projector.scene.projection, projector.scene.view, draw.world);
    for (size_t i = 0; i + 2 < draw.index_count; i += 3) {
        ClipVertex triangle[3], front[4];
        for (int v = 0; v < 3; ++v) triangle[v] = projector.clip(draw, draw.vertices[draw.indices[i + v]]);
        const int count = cut_near(triangle, front);
        for (int second = 2; second < count; ++second) {
            Corner corner[3] = {projector.corner(front[0]), projector.corner(front[second - 1]),
                                projector.corner(front[second])};
            render_triangle(target, draw, corner);
        }
    }
}

std::uint32_t blend(std::uint32_t under, std::uint32_t over, std::uint32_t color) {
    const float alpha = static_cast<float>((over >> 24) * (color >> 24)) / (255.0f * 255.0f);
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float top =
            static_cast<float>((over >> shift) & 255u) * static_cast<float>((color >> shift) & 255u) / 255.0f;
        const float value = top * alpha + static_cast<float>((under >> shift) & 255u) * (1 - alpha);
        out |= static_cast<std::uint32_t>(std::lround(value)) << shift;
    }
    return out;
}

// Keeps the sample inside the picture: a film must not take its edge from the other side.
float inside(float value, int size) {
    const float half = 0.5f / static_cast<float>(size);
    return std::min(std::max(value, half), 1.0f - half);
}

void draw_quad(Image& image, const Quad& quad) {
    const float left = quad.left * static_cast<float>(image.width),
                right = quad.right * static_cast<float>(image.width);
    const float top = quad.top * static_cast<float>(image.height);
    const float bottom = quad.bottom * static_cast<float>(image.height);
    if (right <= left || bottom <= top) return;
    // The pixels whose centre is inside, as Direct3D does.
    const int first_x = std::max(0, static_cast<int>(std::ceil(left - 0.5f)));
    const int end_x = std::min(image.width, static_cast<int>(std::ceil(right - 0.5f)));
    const int first_y = std::max(0, static_cast<int>(std::ceil(top - 0.5f)));
    const int end_y = std::min(image.height, static_cast<int>(std::ceil(bottom - 0.5f)));
    const Image* texture = quad.texture;
    for (int y = first_y; y < end_y; ++y) {
        for (int x = first_x; x < end_x; ++x) {
            std::uint32_t texel = 0xFFFFFFFFu;
            if (texture) {
                const float u = (static_cast<float>(x) + 0.5f - left) / (right - left);
                const float v = (static_cast<float>(y) + 0.5f - top) / (bottom - top);
                texel = packed(sample(*texture, inside(u, texture->width), inside(v, texture->height)));
            }
            std::uint32_t& pixel = image.pixels[static_cast<size_t>(y) * image.width + x];
            pixel = blend(pixel, texel, quad.color);
        }
    }
}

}  // namespace

Image render_software(const Scene& scene, int width, int height) {
    const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height);
    Target target{
        {width, height, std::vector<std::uint32_t>(size, scene.background)}, std::vector<float>(size, 1.0f), scene.fog};
    Projector projector{scene, {}, width, height};
    bool in_front = false;
    for (const Draw& draw : scene.draws) {
        if (draw.front && !in_front) std::fill(target.depth.begin(), target.depth.end(), 1.0f);
        in_front = in_front || draw.front;
        render_draw(target, projector, draw);
    }
    for (const Quad& quad : scene.overlay) draw_quad(target.image, quad);
    return std::move(target.image);
}

}  // namespace fl
