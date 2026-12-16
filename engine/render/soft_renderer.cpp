// Perspective correct triangle rasterizer with a depth buffer. The rules follow Direct3D 9 so that both renderers give
// nearly the same picture: pixel centres at whole numbers plus one half, light per vertex, bilinear textures that
// repeat.
#include "render/soft_renderer.h"

#include <algorithm>
#include <cmath>

namespace fl {
namespace {

struct Corner {
    float x = 0, y = 0;  // pixels
    float z = 0;         // depth 0..1
    float inverse_w = 0;
    float u = 0, v = 0;                             // both divided by w
    float light = 0;                                // divided by w
    float red = 1, green = 1, blue = 1, alpha = 1;  // of the vertex, divided by w
};

struct Target {
    Image image;
    std::vector<float> depth;
    Fog fog;
};

std::uint32_t shade(std::uint32_t texel, std::uint32_t color, float light) {
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const float value =
            static_cast<float>((texel >> shift) & 255u) * static_cast<float>((color >> shift) & 255u) / 255.0f * light;
        out |= static_cast<std::uint32_t>(std::lround(std::min(value, 255.0f))) << shift;
    }
    return out;
}

int wrap(int value, int size) {
    const int rest = value % size;
    return rest < 0 ? rest + size : rest;
}

std::uint32_t sample(const Image& texture, float u, float v) {
    const float x = (u - std::floor(u)) * static_cast<float>(texture.width) - 0.5f;
    const float y = (v - std::floor(v)) * static_cast<float>(texture.height) - 0.5f;
    const int left = static_cast<int>(std::floor(x)), top = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(left), fy = y - static_cast<float>(top);
    const int x0 = wrap(left, texture.width), x1 = wrap(left + 1, texture.width);
    const size_t y0 = static_cast<size_t>(wrap(top, texture.height)) * texture.width;
    const size_t y1 = static_cast<size_t>(wrap(top + 1, texture.height)) * texture.width;
    std::uint32_t out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const auto at = [&](size_t index) { return static_cast<float>((texture.pixels[index] >> shift) & 255u); };
        const float upper = at(y0 + x0) * (1 - fx) + at(y0 + x1) * fx;
        const float lower = at(y1 + x0) * (1 - fx) + at(y1 + x1) * fx;
        out |= static_cast<std::uint32_t>(std::lround(upper * (1 - fy) + lower * fy)) << shift;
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

// The colour of the vertices at a pixel, 0..1 each; `alpha` includes that of the texture.
struct Tint {
    float red, green, blue, alpha;
};

std::uint32_t tinted(std::uint32_t colour, const Tint& tint) {
    const std::uint32_t factor = 0xFF000000u | static_cast<std::uint32_t>(tint.red * 255) << 16 |
                                 static_cast<std::uint32_t>(tint.green * 255) << 8 |
                                 static_cast<std::uint32_t>(tint.blue * 255);
    return shade(colour, factor, 1.0f);
}

std::uint32_t backdrop(std::uint32_t under, std::uint32_t colour, const Tint& tint, Blend blend) {
    return mixed(under, tinted(colour, tint), static_cast<std::uint32_t>(tint.alpha * 255), blend);
}

// `colour` with `share` (0..1) of the fog colour.
std::uint32_t fogged(std::uint32_t colour, std::uint32_t fog, float share) {
    const auto part = static_cast<std::uint32_t>(std::clamp(share, 0.0f, 1.0f) * 255);
    return mixed(colour, fog, part, Blend::Alpha);
}

// Where a pixel lies inside its triangle: the weights of the three corners, which add up to one.
struct Spot {
    const Corner (&corner)[3];
    float weight[3];
    float mix(float Corner::* field) const {
        return weight[0] * corner[0].*field + weight[1] * corner[1].*field + weight[2] * corner[2].*field;
    }
};

void paint(Target& target, const Draw& draw, const Spot& spot, size_t index) {
    const float z = spot.mix(&Corner::z);
    if (z >= target.depth[index] || z < 0) return;
    const float distance = 1.0f / spot.mix(&Corner::inverse_w);
    const auto value = [&](float Corner::* field) { return spot.mix(field) * distance; };
    const std::uint32_t texel =
        draw.texture ? sample(*draw.texture, value(&Corner::u), value(&Corner::v)) : 0xFFFFFFFFu;
    std::uint32_t& pixel = target.image.pixels[index];
    std::uint32_t colour = shade(texel, draw.color, value(&Corner::light));
    const Fog& fog = target.fog;
    const auto part = [&](float Corner::* field) { return std::clamp(value(field), 0.0f, 1.0f); };
    if (!draw.backdrop) {
        target.depth[index] = z;
        if (draw.prelit) colour = tinted(colour, {part(&Corner::red), part(&Corner::green), part(&Corner::blue), 1});
        // distance is that along the view, as Direct3D's vertex fog has it
        const bool foggy = !draw.front && fog.to > fog.from;
        pixel = foggy ? fogged(colour, fog.color, (distance - fog.from) / (fog.to - fog.from)) : colour;
        return;
    }
    const float alpha = part(&Corner::alpha) * static_cast<float>(texel >> 24) / 255.0f;
    // fog swallows the sky: what is added fades to nothing, the rest to the fog colour
    const std::uint32_t seen = fogged(colour, draw.blend == Blend::Add ? 0xFF000000u : fog.color, fog.sky);
    pixel = backdrop(pixel, seen, {part(&Corner::red), part(&Corner::green), part(&Corner::blue), alpha}, draw.blend);
}

float edge(const Corner& a, const Corner& b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

// Pixels exactly on an edge belong to the triangle only for top and left edges (positive area).
bool top_left(const Corner& a, const Corner& b) {
    return (a.y == b.y && b.x > a.x) || b.y < a.y;
}

void fill(Target& target, const Draw& draw, const Corner (&c)[3], float area) {
    const int width = target.image.width, height = target.image.height;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({c[0].x, c[1].x, c[2].x}))));
    const int max_x = std::min(width - 1, static_cast<int>(std::ceil(std::max({c[0].x, c[1].x, c[2].x}))));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min({c[0].y, c[1].y, c[2].y}))));
    const int max_y = std::min(height - 1, static_cast<int>(std::ceil(std::max({c[0].y, c[1].y, c[2].y}))));
    const bool keep[3] = {top_left(c[1], c[2]), top_left(c[2], c[0]), top_left(c[0], c[1])};
    const float scale = 1.0f / area;

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const float w[3] = {edge(c[1], c[2], px, py), edge(c[2], c[0], px, py), edge(c[0], c[1], px, py)};
            if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
            if ((w[0] == 0 && !keep[0]) || (w[1] == 0 && !keep[1]) || (w[2] == 0 && !keep[2])) continue;
            const Spot spot{c, {w[0] * scale, w[1] * scale, w[2] * scale}};
            paint(target, draw, spot, static_cast<size_t>(y) * width + x);
        }
    }
}

// A vertex in clip space, where a triangle can still be cut at the near plane.
struct ClipVertex {
    float x = 0, y = 0, z = 0, w = 1;
    float u = 0, v = 0, light = 0;
    std::uint32_t color = 0xFFFFFFFFu;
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
        const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
        const float lit = scene.ambient + (1 - scene.ambient) * std::max(0.0f, dot(normal, scene.to_light));
        return {moved.x,     moved.y, moved.z, w, vertex.u, vertex.v, draw.backdrop || draw.prelit ? 1.0f : lit,
                vertex.color};
    }

    Corner corner(const ClipVertex& v) const {
        Corner out;
        out.inverse_w = 1.0f / v.w;
        out.x = (v.x * out.inverse_w + 1) * 0.5f * static_cast<float>(width);
        out.y = (1 - v.y * out.inverse_w) * 0.5f * static_cast<float>(height);
        out.z = v.z * out.inverse_w;
        out.u = v.u * out.inverse_w;
        out.v = v.v * out.inverse_w;
        out.light = v.light * out.inverse_w;
        const auto channel = [&](int shift) {
            return static_cast<float>((v.color >> shift) & 255u) / 255.0f * out.inverse_w;
        };
        out.alpha = channel(24);
        out.red = channel(16);
        out.green = channel(8);
        out.blue = channel(0);
        return out;
    }
};

ClipVertex between(const ClipVertex& a, const ClipVertex& b, float share) {
    const auto mix = [share](float from, float to) { return from + (to - from) * share; };
    return {mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z),         mix(a.w, b.w),
            mix(a.u, b.u), mix(a.v, b.v), mix(a.light, b.light), share < 0.5f ? a.color : b.color};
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
    float area = edge(corner[0], corner[1], corner[2].x, corner[2].y);
    // Counter-clockwise on screen (y down) has a negative area.
    if (area == 0 || (area > 0 && !draw.two_sided)) return;
    if (area < 0) {
        std::swap(corner[1], corner[2]);
        area = -area;
    }
    fill(target, draw, corner, area);
}

void render_draw(Target& target, Projector& projector, const Draw& draw) {
    projector.to_clip = projector.scene.projection * projector.scene.view * draw.world;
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
                texel = sample(*texture, inside(u, texture->width), inside(v, texture->height));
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
