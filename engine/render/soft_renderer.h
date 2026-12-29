// Renders a scene on the processor: the reference picture for tests and the fallback without Direct3D 9.
#pragma once
#include "assets/texture.h"
#include "render/scene.h"

namespace fl {

// threads: 0 takes one per core, at most 8. The picture is the same with any number.
// shrink: 2 draws the scene with half as many pixels each way and enlarges it, the overlay keeps every pixel.
Image render_software(const Scene& scene, int width, int height, int threads = 0, int shrink = 1);

}  // namespace fl
