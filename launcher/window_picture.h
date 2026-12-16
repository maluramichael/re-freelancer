// The test switch -shot of the launcher and the setup.
#pragma once
#include <windows.h>

#include <string>

namespace fl {

// Writes the window as it is to a BMP file, also while it lies outside the screen.
void write_window_picture(HWND window, const std::string& path);

}  // namespace fl
