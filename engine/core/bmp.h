// Writes a picture as a 32-bit BMP file, for -shot and for tests.
#pragma once
#include <string>

#include "assets/texture.h"

namespace fl {

// Throws std::runtime_error if the file cannot be written.
void write_bmp(const std::string& path, const Image& image);

}  // namespace fl
