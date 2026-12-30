// A star system seen from near one of its objects. The scenery must outlive the scene.
#pragma once
#include <string>

#include "data/scenery.h"
#include "render/scene.h"

namespace fl {

// The body to look at: the one called `nickname`, without a nickname the largest planet, else the first body.
// Throws std::runtime_error for an unknown nickname or an empty system.
size_t focus_body(const Scenery& scenery, const std::string& nickname);

// The camera circles the focus by `angle`. The lights are those of the system, nebulae do not count here.
Scene show_system(const Scenery& scenery, size_t focus, float angle, float aspect);

}  // namespace fl
