// Textures inside UTF files: DDS (the MIPS node: DXT1, DXT3, DXT5 or plain) and TGA (the MIP0 node: palette or plain).
#pragma once
#include <cstdint>
#include <vector>

#include "core/byte_view.h"

namespace fl {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;  // ARGB, the top row first
    unsigned revision = 0;              // raise it after changing pixels a renderer has seen
};

// Decodes the largest level. Throws std::runtime_error on damaged or unknown data.
Image decode_texture(ByteView data);

}  // namespace fl
