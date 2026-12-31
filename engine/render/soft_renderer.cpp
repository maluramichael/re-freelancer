// Perspective correct triangle rasterizer with a depth buffer. It does what the Direct3D 9 renderer gets from the card
// (docs/architecture.md, "Two renderers"): corners on a grid of 1/256 pixel, pixel centres at one half, light per
// vertex, bilinear textures that repeat, and a pixel that is rounded to 8 bit once, at its end.
// The cores share the draws to compute their corners, then the bands of rows to fill the picture. A pixel only depends
// on what was drawn at its own place before, so any number of threads gives the same picture.
#include "render/soft_renderer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <thread>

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
    if ((size & (size - 1)) == 0) return value & (size - 1);  // nearly every texture: no division
    const int rest = value % size;
    return rest < 0 ? rest + size : rest;
}

using Colour = std::array<float, 4>;  // blue, green, red, alpha; 0..255

std::uint32_t packed(const Colour& colour) {
    std::uint32_t out = 0;
    for (int i = 0; i < 4; ++i) {
        const float up = colour[i] + 0.5f;  // never negative: cutting it rounds, without a call to lround
        out |= static_cast<std::uint32_t>(static_cast<int>(up)) << (8 * i);
    }
    return out;
}

// Through int: the 32 bit compiler converts an unsigned number to float and back with far more steps.
float channel(std::uint32_t colour, int i) {
    return static_cast<float>(static_cast<int>((colour >> (8 * i)) & 255u));
}

// std::floor without a call, for values that fit into an int.
int rounded_down(float value) {
    const int cut = static_cast<int>(value);
    return cut - (value < static_cast<float>(cut));
}

// Where a coordinate lies within one repeat of the texture, 0..1. A file may hold any number.
float repeated(float value) {
    if (value > -1e9f && value < 1e9f) return value - static_cast<float>(rounded_down(value));
    return value - std::floor(value);
}

Colour sample(const Image& texture, float u, float v) {
    const float x = repeated(u) * static_cast<float>(texture.width) - 0.5f;
    const float y = repeated(v) * static_cast<float>(texture.height) - 0.5f;
    const int left = rounded_down(x), top = rounded_down(y);
    // The card weighs the four texels in steps of 1/256. Never negative: cutting rounds, without a call to lround.
    const float across = (x - static_cast<float>(left)) * 256 + 0.5f;
    const float down = (y - static_cast<float>(top)) * 256 + 0.5f;
    const auto fx = static_cast<std::uint32_t>(static_cast<int>(across));
    const auto fy = static_cast<std::uint32_t>(static_cast<int>(down));
    const int x0 = wrap(left, texture.width), x1 = wrap(left + 1, texture.width);
    const size_t y0 = static_cast<size_t>(wrap(top, texture.height)) * texture.width;
    const size_t y1 = static_cast<size_t>(wrap(top + 1, texture.height)) * texture.width;
    const std::uint32_t corners[4] = {texture.pixels[y0 + x0], texture.pixels[y0 + x1], texture.pixels[y1 + x0],
                                      texture.pixels[y1 + x1]};
    Colour out{};
    for (int i = 0; i < 4; ++i) {
        const auto part = [&](int corner) { return (corners[corner] >> (8 * i)) & 255u; };
        const std::uint32_t upper = part(0) * (256 - fx) + part(1) * fx;
        const std::uint32_t lower = part(2) * (256 - fx) + part(3) * fx;
        out[i] = static_cast<float>(static_cast<int>(upper * (256 - fy) + lower * fy)) * (1.0f / 65536);
    }
    return out;
}

// Both colours are in 0..255. DESTCOLOR / SRCCOLOR contributes the same product on each side.
std::uint32_t mixed(std::uint32_t under, std::uint32_t colour, std::uint32_t alpha, Blend blend) {
    if (blend == Blend::None) return colour;
    std::uint32_t out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const std::uint32_t top = (colour >> shift) & 255u, below = (under >> shift) & 255u;
        std::uint32_t value = (top * alpha + below * (255 - alpha) + 127) / 255;
        if (blend == Blend::Add) value = std::min(255u, below + (top * alpha + 127) / 255);
        if (blend == Blend::ModulateTwice) value = std::min(255u, (2 * top * below + 127) / 255);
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

// What is the same for every pixel of a draw.
struct Paint {
    const Draw& draw;
    const Image* texture = nullptr;
    const Image* glow = nullptr;      // the texture that glows
    float tint[3] = {255, 255, 255};  // the draw's colour: blue, green, red
    float away[3] = {0, 0, 0};        // what fog turns them into
    float sky_share = 0;              // of fog on a backdrop: fog swallows the sky, what is added fades to nothing
    std::uint32_t opacity = 255;
    Paint(const Draw& draw, const Fog& fog)
        : draw(draw),
          texture(draw.texture),
          glow(draw.backdrop ? nullptr : draw.glow_texture),
          sky_share(std::clamp(fog.sky, 0.0f, 1.0f)),
          opacity(opacity_level(draw.coverage())) {
        for (int i = 0; i < 3; ++i) {
            tint[i] = channel(draw.color, i);
            away[i] = draw.blend == Blend::Add ? 0.0f : channel(fog.color, i);
        }
    }
};

// In the order of Direct3D 9: texture times colour, the texture that glows, then fog, then over what is there.
void paint(Target& target, const Paint& constant, const Spot& spot, size_t index) {
    const Draw& draw = constant.draw;
    const float z = spot.mix(&Corner::z);
    if (z >= target.depth[index] || z < 0) return;
    const float distance = 1.0f / spot.mix(&Corner::inverse_w);
    const auto value = [&](float Corner::* field) { return spot.mix(field) * distance; };
    const auto part = [&](float Corner::* field) { return std::clamp(value(field), 0.0f, 1.0f); };
    Colour colour =
        constant.texture ? sample(*constant.texture, value(&Corner::u), value(&Corner::v)) : Colour{255, 255, 255, 255};
    const Colour glow = constant.glow ? sample(*constant.glow, value(&Corner::u), value(&Corner::v)) : Colour{};
    const Fog& fog = target.fog;
    float share = 0;  // of the fog colour
    // distance is that along the view, as Direct3D's vertex fog has it
    if (draw.backdrop)
        share = constant.sky_share;
    else if (!draw.front && fog.to > fog.from)
        share = std::clamp((distance - fog.from) / (fog.to - fog.from), 0.0f, 1.0f);
    const bool unlit = draw.backdrop || draw.prelit;  // else the light of a corner holds the draw's colour already
    constexpr float Corner::* kChannels[3] = {&Corner::blue, &Corner::green, &Corner::red};
    for (int i = 0; i < 3; ++i) {
        if (unlit) colour[i] = colour[i] * constant.tint[i] / 255.0f;
        const float lit = std::min(colour[i] * part(kChannels[i]) + glow[i], 255.0f);
        colour[i] = lit + (constant.away[i] - lit) * share;
    }
    std::uint32_t& pixel = target.image.pixels[index];
    const std::uint32_t opacity = constant.opacity;
    Blend blend = draw.blend;
    if (draw.backdrop) {
        colour[3] = blend == Blend::Add ? 255.0f : colour[3] * part(&Corner::alpha);
    } else if (draw.transparent()) {
        colour[3] *= static_cast<float>(opacity) / 255.0f;
    } else {
        target.depth[index] = z;
        colour[3] = static_cast<float>(opacity);
        blend = opacity < 255 ? Blend::Alpha : Blend::None;
    }
    const std::uint32_t seen = packed(colour);
    pixel = 0xFF000000u | mixed(pixel, seen, seen >> 24, blend);
}

// The edge function of a to b along the row y. Exact in double: the corners lie on the grid of 1/256 pixel.
struct Edge {
    double along = 0, rise = 0, start = 0;
    Edge(const Corner& a, const Corner& b, float y)
        : along((static_cast<double>(b.x) - a.x) * (static_cast<double>(y) - a.y)),
          rise(static_cast<double>(b.y) - a.y),
          start(a.x) {}
    double at(float x) const { return along - rise * (static_cast<double>(x) - start); }
};

// Pixels exactly on an edge belong to the triangle only for top and left edges (positive area).
bool top_left(const Corner& a, const Corner& b) {
    return (a.y == b.y && b.x > a.x) || b.y < a.y;
}

// A triangle that is ready to be filled: on screen, wound one way, with the rows it can touch.
struct Triangle {
    const Draw* draw = nullptr;
    Corner corner[3];
    double area = 0;
    int top = 0, bottom = 0;  // first and last row
};

// The rows of the picture one thread fills.
struct Band {
    int top = 0, end = 0;
};

void fill(Target& target, const Triangle& triangle, Band band) {
    const Paint constant(*triangle.draw, target.fog);
    const Corner(&c)[3] = triangle.corner;
    const int width = target.image.width;
    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({c[0].x, c[1].x, c[2].x}))));
    const int max_x = std::min(width - 1, static_cast<int>(std::ceil(std::max({c[0].x, c[1].x, c[2].x}))));
    const int min_y = std::max(band.top, triangle.top), max_y = std::min(band.end - 1, triangle.bottom);
    const bool keep[3] = {top_left(c[1], c[2]), top_left(c[2], c[0]), top_left(c[0], c[1])};
    const double scale = 1.0 / triangle.area;

    for (int y = min_y; y <= max_y; ++y) {
        bool entered = false;
        const float py = static_cast<float>(y) + 0.5f;
        const Edge edges[3] = {{c[1], c[2], py}, {c[2], c[0], py}, {c[0], c[1], py}};
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const double w[3] = {edges[0].at(px), edges[1].at(px), edges[2].at(px)};
            if (w[0] < 0 || w[1] < 0 || w[2] < 0) {
                if (entered) break;  // a triangle is convex: nothing more in this row
                continue;
            }
            entered = true;
            if ((w[0] == 0 && !keep[0]) || (w[1] == 0 && !keep[1]) || (w[2] == 0 && !keep[2])) continue;
            const Spot spot{
                c,
                {static_cast<float>(w[0] * scale), static_cast<float>(w[1] * scale), static_cast<float>(w[2] * scale)}};
            paint(target, constant, spot, static_cast<size_t>(y) * width + x);
        }
    }
}

// A vertex in clip space, where a triangle can still be cut at the near plane.
struct ClipVertex {
    float x = 0, y = 0, z = 0, w = 1;
    float u = 0, v = 0;
    Colour color{};  // 0..1: of the vertex, or the light times the colour of the draw
};

// What reaches a corner, before the colour of the material.
Vec3 light_on(const SceneLighting& lighting, Vec3 point, Vec3 normal) {
    Vec3 sum = in_8_bit(lighting.ambient);
    for (size_t i = 0; i < lighting.count; ++i) {
        const SceneLight& light = lighting.lights[i];
        Vec3 towards = light.at;
        float strength = 1;
        if (light.point) {
            const Vec3 way = light.at - point;
            const float distance = length(way);
            if (distance > light.range || distance <= 0) continue;
            towards = way * (1.0f / distance);
            const Vec3 fading = light.fading;
            strength = 1.0f / (fading.x + (fading.y + fading.z * distance) * distance);
        }
        sum = sum + light.color * (std::max(0.0f, dot(normal, towards)) * strength);
    }
    return sum;
}

struct Projector {
    const SceneLighting& lighting;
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
        const Vec3 light = light_on(lighting, transform_point(draw.world, p), normal);
        const float lit[3] = {light.z, light.y, light.x};  // blue first, as the channels
        for (int i = 0; i < 3; ++i)
            out.color[i] = std::min(1.0f, channel(draw.color, i) / 255.0f * lit[i] + channel(draw.glow, i) / 255.0f);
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

void add_triangle(std::vector<Triangle>& out, const Draw& draw, Corner (&corner)[3], int height) {
    double area = Edge(corner[0], corner[1], corner[2].y).at(corner[2].x);
    // Counter-clockwise on screen (y down) has a negative area.
    if (area == 0 || (area > 0 && !draw.two_sided)) return;
    if (area < 0) {
        std::swap(corner[1], corner[2]);
        area = -area;
    }
    const int top = std::max(0, static_cast<int>(std::floor(std::min({corner[0].y, corner[1].y, corner[2].y}))));
    const int bottom =
        std::min(height - 1, static_cast<int>(std::ceil(std::max({corner[0].y, corner[1].y, corner[2].y}))));
    if (top <= bottom) out.push_back({&draw, {corner[0], corner[1], corner[2]}, area, top, bottom});
}

void add_draw(std::vector<Triangle>& out, const Scene& scene, const Draw& draw, const Image& on) {
    const Projector projector{scene.lightings.at(draw.light), clip_matrix(scene.projection, scene.view, draw.world),
                              on.width, on.height};
    for (size_t i = 0; i + 2 < draw.index_count; i += 3) {
        ClipVertex triangle[3], front[4];
        for (int v = 0; v < 3; ++v) triangle[v] = projector.clip(draw, draw.vertices[draw.indices[i + v]]);
        const int count = cut_near(triangle, front);
        for (int second = 2; second < count; ++second) {
            Corner corner[3] = {projector.corner(front[0]), projector.corner(front[second - 1]),
                                projector.corner(front[second])};
            add_triangle(out, draw, corner, on.height);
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

void draw_quad(Image& image, const Quad& quad, Band band) {
    const float left = quad.left * static_cast<float>(image.width),
                right = quad.right * static_cast<float>(image.width);
    const float top = quad.top * static_cast<float>(image.height);
    const float bottom = quad.bottom * static_cast<float>(image.height);
    if (right <= left || bottom <= top) return;
    // The pixels whose centre is inside, as Direct3D does.
    const int first_x = std::max(0, static_cast<int>(std::ceil(left - 0.5f)));
    const int end_x = std::min(image.width, static_cast<int>(std::ceil(right - 0.5f)));
    const int first_y = std::max(band.top, static_cast<int>(std::ceil(top - 0.5f)));
    const int end_y = std::min(band.end, static_cast<int>(std::ceil(bottom - 0.5f)));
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

// Runs work(0) to work(count - 1); each thread takes the next number when it is done with one.
template <class Work>
void share_out(int threads, int count, const Work& work) {
    std::atomic<int> next{0};
    const auto run = [&] {
        for (int i = next.fetch_add(1); i < count; i = next.fetch_add(1)) work(i);
    };
    std::vector<std::thread> helpers;
    for (int i = 1; i < threads; ++i) helpers.emplace_back(run);
    run();
    for (std::thread& helper : helpers) helper.join();
}

// The triangles come per draw, in the order of the draws.
void render_band(Target& target, const std::vector<std::vector<Triangle>>& draws, Band band) {
    const size_t width = static_cast<size_t>(target.image.width);
    bool in_front = false;
    for (const std::vector<Triangle>& triangles : draws)
        for (const Triangle& triangle : triangles) {
            if (triangle.draw->front && !in_front)
                std::fill(target.depth.begin() + band.top * width, target.depth.begin() + band.end * width, 1.0f);
            in_front = in_front || triangle.draw->front;
            fill(target, triangle, band);
        }
}

// Each pixel of `small` becomes `shrink` pixels each way.
void enlarge(const Image& small, Image& image, int shrink, Band band) {
    for (int y = band.top; y < band.end; ++y) {
        const size_t from = static_cast<size_t>(y / shrink) * small.width;
        const size_t to = static_cast<size_t>(y) * image.width;
        for (int x = 0; x < image.width; ++x) image.pixels[to + x] = small.pixels[from + x / shrink];
    }
}

}  // namespace

Image render_software(const Scene& scene, int width, int height, SoftwareOptions options) {
    const int shrink = options.shrink;
    const int inner_width = (width + shrink - 1) / shrink, inner_height = (height + shrink - 1) / shrink;
    const size_t size = static_cast<size_t>(inner_width) * static_cast<size_t>(inner_height);
    Target target;  // filled in steps: gcc 16 takes the list of all three for uninitialised memory
    target.image = {inner_width, inner_height, std::vector<std::uint32_t>(size, scene.background)};
    target.depth.assign(size, 1.0f);
    target.fog = scene.fog;
    constexpr int kRows = 16, kMostThreads = 8;
    int threads = options.threads;
    if (threads <= 0) threads = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, kMostThreads);
    const std::vector<size_t> order = draw_order(scene);
    std::vector<std::vector<Triangle>> triangles(order.size());
    share_out(threads, static_cast<int>(order.size()),
              [&](int i) { add_draw(triangles[i], scene, scene.draws[order[i]], target.image); });
    // Narrow bands: the sky or a station may fill one part of the picture only.
    const auto in_bands = [&](int rows, const auto& work) {
        share_out(threads, (rows + kRows - 1) / kRows,
                  [&](int i) { work(Band{i * kRows, std::min((i + 1) * kRows, rows)}); });
    };
    in_bands(inner_height, [&](Band band) { render_band(target, triangles, band); });
    Image image = shrink == 1 ? std::move(target.image)
                              : Image{width, height, std::vector<std::uint32_t>(static_cast<size_t>(width) * height)};
    in_bands(height, [&](Band band) {
        if (shrink != 1) enlarge(target.image, image, shrink, band);
        for (const Quad& quad : scene.overlay) draw_quad(image, quad, band);
    });
    return image;
}

}  // namespace fl
