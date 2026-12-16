// Renders a scene on the processor: the reference picture for tests and the fallback without Direct3D 9.
#pragma once
#include "assets/texture.h"
#include "render/scene.h"

namespace fl {

Image render_software(const Scene& scene, int width, int height);

}  // namespace fl
