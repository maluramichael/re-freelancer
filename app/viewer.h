// The window that shows one model, turning. Windows only for now; macOS follows with anvil::sdl.
#pragma once
#include <string>

#include "assets/material.h"
#include "assets/model.h"

namespace fl {

// Runs until the window is closed. `renderer` is "auto", "d3d9" or "gdi".
int run_viewer(const Model& model, const MaterialLibrary& materials, const std::string& renderer);

// Tells a player who started the program with a double click why nothing opens.
void show_error(const char* text);

}  // namespace fl
