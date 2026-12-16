// Planets (.sph): a radius and six materials, one for each side of a cube that is blown up to a ball.
#pragma once
#include "assets/model.h"

namespace fl {

// One part with one group per side. Throws std::runtime_error on damaged data.
// ponytail: the seventh material (the atmosphere) is left out until the renderers can blend.
Model load_sphere(const Utf& utf);

}  // namespace fl
