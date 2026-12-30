// The way along a MOTION_PATH of a scene script.
#pragma once
#include <vector>

#include "core/math.h"
#include "data/scene_script.h"

namespace fl {

// Place and turn after this share (0..1) of the path's length.
Mat4 along_path(const std::vector<ScenePathPoint>& path, float share);

}  // namespace fl
