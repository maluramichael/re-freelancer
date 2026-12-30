// What Metal and OpenGL send to the card for a scene: the numbers of a draw and of a flat rectangle as both shaders
// read them, and the vertices and indices of a frame in one piece.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "render/scene.h"

namespace fl {

static_assert(sizeof(Vertex) == 36, "the shaders read Vertex as it lies in memory");

// Both with the layout that the shaders have (DrawParams and QuadParams for Metal, Params and quad for OpenGL): only
// groups of four, so that std140 is the same.
struct CardDraw {
    float clip[4][4];
    float world[3][4];
    float light_at[SceneLighting::kMost][4];
    float light_color[SceneLighting::kMost][4];
    float light_fading[SceneLighting::kMost][4];
    float ambient[4];
    float color[4];
    float glow[4];
    float fog_color[4];
    float size[4];
    float fog[4];
    std::uint32_t flags[4];
};
struct CardQuad {
    float edges[4];
    float whole[4];
    float color[4];
    float size[4];
};

bool drawable(const Draw& draw);
struct PictureSize {
    int width = 0, height = 0;
};
// Which textures of a draw the card has.
struct Loaded {
    bool texture = false, glow = false;
};
CardDraw params_of(const Draw& draw, const Scene& scene, PictureSize size, Loaded loaded);
// false if no pixel centre lies inside.
bool place(const Quad& quad, PictureSize size, bool textured, CardQuad& p);

// Many draws share one mesh and point into it at different places: what overlaps is copied once.
class FrameData {
public:
    void add(const void* data, size_t bytes);
    // Joins the ranges and gives every one a place that is a multiple of `alignment`. Returns the size of all.
    size_t arrange(size_t alignment);
    void copy_to(void* buffer) const;
    // Where `data`, or what it lies in, was put.
    size_t offset_of(const void* data) const;

private:
    // A stretch of memory that draws point into, and where it lies in the buffer of the frame.
    struct Range {
        const std::uint8_t* begin = nullptr;
        const std::uint8_t* end = nullptr;
        size_t offset = 0;
    };
    std::vector<Range> ranges_;
};

}  // namespace fl
