// A draw of a set or of a prop with the light of its group baked into its vertices.
#pragma once
#include <vector>

#include "data/stage.h"
#include "render/scene.h"

namespace fl {

class LitDraw {
public:
    // `draw` as add_model made it: it comes back prelit and pointing into this. The work is only done again when its
    // place or the light that reaches it changed.
    void light(Draw& draw, const Lighting& lighting, LitBy by);

private:
    bool holds(const Draw& draw, const Lighting& lighting) const;

    std::vector<Vertex> vertices_;
    const Vertex* source_ = nullptr;
    Mat4 world_;
    std::uint32_t color_ = 0;
    std::uint32_t glow_ = 0;
    Lighting mine_;  // what the vertices hold: of the lighting only what reaches it
};

}  // namespace fl
