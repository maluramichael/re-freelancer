// What a renderer gets per frame. All renderers (software, Direct3D 9, Metal) draw the same scene.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/mesh.h"
#include "assets/texture.h"
#include "core/math.h"

namespace fl {

// How a backdrop is put over what is there.
enum class Blend { None, Alpha, Add };

struct Draw {
    const Vertex* vertices = nullptr;  // the indices count from here
    size_t vertex_count = 0;
    const std::uint16_t* indices = nullptr;
    size_t index_count = 0;
    const Image* texture = nullptr;       // nullptr: the colour alone
    const Image* glow_texture = nullptr;  // added after light, colour and texture, before the fog; not for a backdrop
    std::uint32_t color = 0xFFFFFFFFu;
    std::uint32_t glow = 0;     // the material's own light, added to what reaches a corner; not if prelit or a backdrop
    bool two_sided = false;     // otherwise only counter-clockwise triangles are drawn
    bool backdrop = false;      // sky: no light, no depth, coloured by its vertices, mixed as `blend` says
    bool prelit = false;        // the vertex colours already hold the light (rooms)
    bool front = false;         // a cockpit: over all draws before it (the depth is cleared), and without fog
    Blend blend = Blend::None;  // only used for a backdrop
    float opacity = 1;          // of anything but a backdrop: below 1 it is mixed over what is there, and leaves depth
    Mat4 world;
};

// The opacity as the cards take it, 0..255.
inline std::uint32_t opacity_level(float opacity) {
    return static_cast<std::uint32_t>(std::lround(std::clamp(opacity, 0.0f, 1.0f) * 255.0f));
}

// A flat rectangle over the scene: menus, text and films. Positions are shares of the picture, 0..1 from the top left.
struct Quad {
    float left = 0, top = 0, right = 1, bottom = 1;
    const Image* texture = nullptr;     // nullptr: the colour alone
    std::uint32_t color = 0xFFFFFFFFu;  // multiplies the texture; its alpha blends
};

// Linear fog over what lies between `from` and `to`; `sky` is how much of it the backdrop gets. None if to <= from.
struct Fog {
    std::uint32_t color = 0xFF000000u;
    float from = 0, to = 0, sky = 0;
};

struct Scene {
    Fog fog;
    std::vector<Draw> draws;
    std::vector<Quad> overlay;  // drawn after `draws`, in order
    Mat4 view;
    Mat4 projection;
    Vec3 to_light{0, 1, 0};  // unit vector towards the only light, world space
    float ambient = 0.25f;   // share of the colour that is there without the light
    std::uint32_t background = 0xFF000000u;
};

}  // namespace fl
