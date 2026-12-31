// What a renderer gets per frame. All renderers (software, Direct3D 9, Metal, OpenGL) draw the same scene.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/mesh.h"
#include "assets/texture.h"
#include "core/bounds.h"
#include "core/math.h"

namespace fl {

// How a draw is put over what is there.
enum class Blend { None, Alpha, Add, ModulateTwice };

struct Draw {
    const Vertex* vertices = nullptr;  // the indices count from here
    size_t vertex_count = 0;
    const std::uint16_t* indices = nullptr;
    size_t index_count = 0;
    const Image* texture = nullptr;       // nullptr: the colour alone
    const Image* glow_texture = nullptr;  // added after light, colour and texture, before the fog; not for a backdrop
    std::uint32_t color = 0xFFFFFFFFu;
    size_t light = 0;        // which of the scene's lightings; not if prelit or a backdrop
    std::uint32_t glow = 0;  // the material's own light, added to what reaches a corner; not if prelit or a backdrop
    bool two_sided = false;  // otherwise only counter-clockwise triangles are drawn
    bool backdrop = false;   // sky: no light, no depth, coloured by its vertices, mixed as `blend` says
    bool prelit = false;     // the vertex colours already hold the light (rooms)
    bool front = false;      // a cockpit: over all draws before it (the depth is cleared), and without fog
    Blend blend = Blend::None;
    float material_opacity = 1;  // Oc, multiplied by the diffuse texture alpha on blended meshes
    float opacity = 1;           // fade applied by the game (e.g. cloak)
    Mat4 world;
    Sphere bounds;  // in the draw's local space, including for cached room geometry

    bool transparent() const { return !backdrop && blend != Blend::None; }
    float coverage() const { return transparent() ? material_opacity * opacity : opacity; }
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

// A light as Direct3D 9 has it: from a direction, or from a point with a range and 1 / (a + b * d + c * d * d).
struct SceneLight {
    Vec3 color{0.75f, 0.75f, 0.75f};
    Vec3 at{0, 1, 0};  // unit vector towards the light, of a point light its place; world space
    bool point = false;
    float range = 0;       // of a point light: nothing beyond
    Vec3 fading{1, 0, 0};  // of a point light: a, b, c
};

// What light reaches one object. Material colour * (ambient + lights) ends at white together with what glows.
struct SceneLighting {
    static constexpr size_t kMost = 4;  // as many as the original gives an object
    Vec3 ambient{0.25f, 0.25f, 0.25f};
    std::array<SceneLight, kMost> lights;
    size_t count = 1;
};

// One white light and a grey share that is there without it, together white.
inline SceneLighting grey_lighting(Vec3 to_light, float ambient = 0.25f) {
    const float share = 1 - ambient;
    SceneLighting lighting;
    lighting.ambient = {ambient, ambient, ambient};
    lighting.lights[0].color = {share, share, share};
    lighting.lights[0].at = to_light;
    return lighting;
}

// The cards take the ambient light as a colour, so in 8 bit.
inline Vec3 in_8_bit(Vec3 color) {
    const auto rounded = [](float value) { return std::round(value * 255.0f) / 255.0f; };
    return {rounded(color.x), rounded(color.y), rounded(color.z)};
}

enum class Culling { Frustum, None };

struct Scene {
    Fog fog;
    std::vector<Draw> draws;
    std::vector<Quad> overlay;  // drawn after `draws`, in order
    Mat4 view;
    Mat4 projection;
    std::vector<SceneLighting> lightings =
        std::vector<SceneLighting>(1);  // never empty; a model that is added takes the last one
    std::uint32_t background = 0xFF000000u;
    Culling culling = Culling::Frustum;

    bool culls() const { return culling == Culling::Frustum && projection.m[3][2] != 0; }

    void light_from(size_t first, const SceneLighting& lighting) {
        const size_t index = lightings.size();
        lightings.push_back(lighting);
        for (size_t i = first; i < draws.size(); ++i) draws[i].light = index;
    }
};

// Opaque geometry, then blended meshes back to front, then trailing effects. The cockpit has its own depth buffer.
std::vector<size_t> draw_order(const Scene& scene);

}  // namespace fl
