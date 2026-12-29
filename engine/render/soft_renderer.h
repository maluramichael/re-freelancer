// Renders a scene on the processor: the reference picture for tests and the fallback without Direct3D 9.
#pragma once
#include "assets/texture.h"
#include "render/scene.h"

namespace fl {

struct SoftwareOptions {
    int threads = 0;  // 0: one per core, at most 8. The picture is the same with any number.
    int shrink = 1;   // 2: the scene with half as many pixels each way, enlarged; the overlay keeps every pixel
};

Image render_software(const Scene& scene, int width, int height, SoftwareOptions options = {});

}  // namespace fl
