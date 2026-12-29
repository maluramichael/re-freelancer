// The performance display of anvil (re/perf.h) as one flat rectangle over a scene. Only for the scene that goes to
// the window: pictures that are read back are drawn without it.
#pragma once
#include <cstdint>

#include "assets/texture.h"
#include "re/perf.h"
#include "render/scene.h"

namespace fl {

class PerformanceOverlay {
public:
    re::perf::Display& display() { return display_; }
    // Counts one presented frame and, if there is something to show, puts it over the scene. The picture lives here:
    // this object must outlive the renderer's use of the scene.
    void add_to(Scene& scene, int width, int height);

private:
    re::perf::Display display_;
    Image picture_;  // the display's picture enlarged, one texel to one pixel
    std::uint32_t revision_ = 0;
};

}  // namespace fl
