// What a renderer gets per frame. Both renderers (software and Direct3D 9) draw the same scene.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/mesh.h"
#include "assets/texture.h"
#include "core/math.h"

namespace fl {

struct Draw {
    const Vertex* vertices = nullptr;  // the indices count from here
    size_t vertex_count = 0;
    const std::uint16_t* indices = nullptr;
    size_t index_count = 0;
    const Image* texture = nullptr;  // nullptr: the colour alone
    std::uint32_t color = 0xFFFFFFFFu;
    bool two_sided = false;  // otherwise only counter-clockwise triangles are drawn
    Mat4 world;
};

struct Scene {
    std::vector<Draw> draws;
    Mat4 view;
    Mat4 projection;
    Vec3 to_light{0, 1, 0};  // unit vector towards the only light, world space
    float ambient = 0.25f;   // share of the colour that is there without the light
    std::uint32_t background = 0xFF000000u;
};

}  // namespace fl
