// For the tests that compare a renderer on the graphics card with the software renderer (test_display.cpp for
// Direct3D 9, card_cases.cpp for Metal and OpenGL).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "assets/mesh.h"
#include "assets/texture.h"
#include "render/scene.h"

namespace fl::test {

// Share of the pixels where one colour channel differs by more than `levels`.
inline double share_off(const fl::Image& a, const fl::Image& b, int levels) {
    if (a.pixels.size() != b.pixels.size() || a.pixels.empty()) return 1.0;
    size_t different = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i)
        for (int shift = 0; shift < 24; shift += 8)
            if (std::abs(static_cast<int>((a.pixels[i] >> shift) & 255u) -
                         static_cast<int>((b.pixels[i] >> shift) & 255u)) > levels) {
                ++different;
                break;
            }
    return static_cast<double>(different) / static_cast<double>(a.pixels.size());
}

// Two triangles without any game data. Positions are pixels of a 256x256 picture, so both renderers compute the same
// corners from them (identity view and projection).
struct Box {
    float left, top, right, bottom;
};

struct Panel {
    std::vector<fl::Vertex> vertices;
    std::vector<std::uint16_t> indices{0, 1, 2, 0, 2, 3};

    Panel(const Box& box, float depth, float repeat = 1) {
        const auto corner = [&](float x, float y, float u, float v) {
            vertices.push_back({{x / 128 - 1, 1 - y / 128, depth}, {0, 0, 1}, 0xFFFFFFFFu, u, v});
        };
        corner(box.left, box.top, 0, 0);
        corner(box.right, box.top, repeat, 0);
        corner(box.right, box.bottom, repeat, repeat);
        corner(box.left, box.bottom, 0, repeat);
    }
    fl::Draw draw(std::uint32_t color, const fl::Image* texture = nullptr) const {
        fl::Draw out;
        out.vertices = vertices.data();
        out.vertex_count = vertices.size();
        out.indices = indices.data();
        out.index_count = indices.size();
        out.texture = texture;
        out.color = color;
        out.two_sided = true;
        out.prelit = true;  // no light: the colour as it is
        return out;
    }
};

// What a material gives itself, without light: its colour alone, before the texture, and a texture over both.
inline fl::Scene glowing_scene(const Panel& panel, const Panel& windows, const fl::Image& texture) {
    fl::Scene scene;
    scene.lightings = {fl::grey_lighting({0, 0, -1}, 0)};  // the panels face away from it
    for (const Panel* one : {&panel, &windows}) {
        scene.draws.push_back(one->draw(0xFFFFFFFFu));
        scene.draws.back().prelit = false;
    }
    scene.draws[0].glow = 0x00403010u;
    scene.draws[1].glow_texture = &texture;
    scene.draws.push_back(windows.draw(0xFF406080u));  // of a room: its light is in the corners
    for (fl::Draw* one : {&scene.draws[1], &scene.draws[2]}) one->texture = &texture;
    scene.draws[2].glow_texture = &texture;
    scene.draws[2].world.m[1][3] = -1;  // lower half
    return scene;
}

// Light in colours: an ambient light, two directions that together go over white, and a point light near the panel,
// which counts for each corner.
inline fl::Scene coloured_light_scene(const Panel& above, const Panel& below) {
    fl::Scene scene;
    fl::SceneLighting directions, lamp;
    directions.ambient = {30 / 255.0f, 50 / 255.0f, 80 / 255.0f};
    directions.count = 2;
    directions.lights[0].color = {0.9f, 0.5f, 0.1f};
    directions.lights[0].at = {0, 0, 1};
    directions.lights[1].color = {0.8f, 0.2f, 0.3f};
    directions.lights[1].at = {0, 0.6f, 0.8f};
    lamp.ambient = directions.ambient;
    lamp.lights[0].color = {0.2f, 0.9f, 0.6f};
    lamp.lights[0].at = {-0.5f, -0.5f, 1.1f};
    lamp.lights[0].point = true;
    lamp.lights[0].range = 1.2f;
    lamp.lights[0].fading = {0.5f, 0.1f, 0.8f};
    scene.lightings = {directions, lamp};
    for (const Panel* one : {&above, &below}) {
        scene.draws.push_back(one->draw(0xFF80C0FFu));
        scene.draws.back().prelit = false;
        scene.draws.back().light = scene.draws.size() - 1;
    }
    return scene;
}

}  // namespace fl::test
