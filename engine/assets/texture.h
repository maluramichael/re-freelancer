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

// Which way a TGA is read: as its header says, or with the row the file stores first on top.
enum class TgaRows { ByHeader, AsStored };

// Decodes the largest level. Throws std::runtime_error on damaged or unknown data.
Image decode_texture(ByteView data, TgaRows rows = TgaRows::ByHeader);

}  // namespace fl
