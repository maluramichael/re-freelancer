// The window that shows a moving scene. Windows only for now; macOS follows with anvil::sdl.
#pragma once
#include <functional>
#include <string>

#include "render/scene.h"

namespace fl {

// The scene after so many seconds, for a picture of this width divided by height.
using SceneAt = std::function<Scene(double seconds, float aspect)>;

// Runs until the window is closed. `renderer` is "auto", "d3d9" or "gdi"; the title is UTF-8.
int run_viewer(const std::string& title, const SceneAt& scene_at, const std::string& renderer);

// Tells a player who started the program with a double click why nothing opens.
void show_error(const char* text);

}  // namespace fl
