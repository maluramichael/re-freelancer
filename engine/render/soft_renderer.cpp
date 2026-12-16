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
    float u = 0, v = 0;  // both divided by w
    float light = 0;     // divided by w
};

struct Target {
    Image image;
    std::vector<float> depth;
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
            const auto mix = [&](float Corner::* field) {
                return (w[0] * c[0].*field + w[1] * c[1].*field + w[2] * c[2].*field) * scale;
            };
            const size_t index = static_cast<size_t>(y) * width + x;
            const float z = mix(&Corner::z);
            if (z >= target.depth[index] || z < 0) continue;
            const float distance = 1.0f / mix(&Corner::inverse_w);
            const std::uint32_t texel =
                draw.texture ? sample(*draw.texture, mix(&Corner::u) * distance, mix(&Corner::v) * distance)
                             : 0xFFFFFFFFu;
            target.depth[index] = z;
            target.image.pixels[index] = shade(texel, draw.color, mix(&Corner::light) * distance);
        }
    }
}

struct Projector {
    const Scene& scene;
    Mat4 to_clip;
    int width = 0, height = 0;

    // false if the vertex is behind the camera.
    bool project(const Draw& draw, const Vertex& vertex, Corner& out) const {
        const Vec3 p = vertex.position;
        const float(&m)[4][4] = to_clip.m;
        const float w = m[3][0] * p.x + m[3][1] * p.y + m[3][2] * p.z + m[3][3];
        if (w <= 1e-5f) return false;
        const Vec3 clip = transform_point(to_clip, p);
        const Vec3 normal = normalize(transform_direction(draw.world, vertex.normal));
        const float light = scene.ambient + (1 - scene.ambient) * std::max(0.0f, dot(normal, scene.to_light));
        out.inverse_w = 1.0f / w;
        out.x = (clip.x * out.inverse_w + 1) * 0.5f * static_cast<float>(width);
        out.y = (1 - clip.y * out.inverse_w) * 0.5f * static_cast<float>(height);
        out.z = clip.z * out.inverse_w;
        out.u = vertex.u * out.inverse_w;
        out.v = vertex.v * out.inverse_w;
        out.light = light * out.inverse_w;
        return true;
    }
};

void render_draw(Target& target, Projector& projector, const Draw& draw) {
    projector.to_clip = projector.scene.projection * projector.scene.view * draw.world;
    for (size_t i = 0; i + 2 < draw.index_count; i += 3) {
        Corner corner[3];
        // ponytail: triangles that cross the camera plane are dropped. Clip them once the camera can fly (wave 4).
        if (!projector.project(draw, draw.vertices[draw.indices[i]], corner[0]) ||
            !projector.project(draw, draw.vertices[draw.indices[i + 1]], corner[1]) ||
            !projector.project(draw, draw.vertices[draw.indices[i + 2]], corner[2]))
            continue;
        float area = edge(corner[0], corner[1], corner[2].x, corner[2].y);
        // Counter-clockwise on screen (y down) has a negative area.
        if (area == 0 || (area > 0 && !draw.two_sided)) continue;
        if (area < 0) {
            std::swap(corner[1], corner[2]);
            area = -area;
        }
        fill(target, draw, corner, area);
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
    Target target{{width, height, std::vector<std::uint32_t>(size, scene.background)}, std::vector<float>(size, 1.0f)};
    Projector projector{scene, {}, width, height};
    for (const Draw& draw : scene.draws) render_draw(target, projector, draw);
    for (const Quad& quad : scene.overlay) draw_quad(target.image, quad);
    return std::move(target.image);
}

}  // namespace fl
