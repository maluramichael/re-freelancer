// DDS and TGA after their public descriptions; the DXT block layout is the one of Direct3D (BC1 to BC3).
#include "assets/texture.h"

#include <stdexcept>

namespace fl {
namespace {

constexpr int kMaxSide = 4096;

constexpr std::uint32_t argb(std::uint32_t a, std::uint32_t r, std::uint32_t g, std::uint32_t b) {
    return (a << 24) | (r << 16) | (g << 8) | b;
}

Image blank(int width, int height) {
    if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide)
        throw std::runtime_error("texture size out of range");
    Image image{width, height, {}};
    image.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    return image;
}

// Scales the masked bits of a pixel to 0..255; `fallback` if the format has no such channel.
std::uint32_t channel(std::uint32_t pixel, std::uint32_t mask, std::uint32_t fallback) {
    if (!mask) return fallback;
    std::uint32_t shift = 0;
    while (!((mask >> shift) & 1u)) ++shift;
    const std::uint32_t top = mask >> shift;
    return ((pixel & mask) >> shift) * 255u / top;
}

struct Masks {
    std::uint32_t red, green, blue, alpha;
};

std::uint32_t unpack(std::uint32_t pixel, const Masks& masks) {
    return argb(channel(pixel, masks.alpha, 255), channel(pixel, masks.red, 0), channel(pixel, masks.green, 0),
                channel(pixel, masks.blue, 0));
}

std::uint32_t read_pixel(ByteView data, size_t offset, size_t bytes) {
    const ByteView field = data.slice(offset, bytes);
    std::uint32_t pixel = 0;
    for (size_t i = 0; i < bytes; ++i) pixel |= static_cast<std::uint32_t>(field.data[i]) << (8 * i);
    return pixel;
}

// The two end colours of a block in 5:6:5 and the two mixed between them.
void color_table(ByteView block, bool allow_transparent, std::uint32_t (&colors)[4]) {
    const Masks rgb565{0xF800, 0x07E0, 0x001F, 0};
    const auto first = block.read<std::uint16_t>(0);
    const auto second = block.read<std::uint16_t>(2);
    colors[0] = unpack(first, rgb565);
    colors[1] = unpack(second, rgb565);
    const bool four = !allow_transparent || first > second;
    const auto mix = [&](std::uint32_t wa, std::uint32_t wb) {
        std::uint32_t out = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8)
            out |= ((((colors[0] >> shift) & 255u) * wa + ((colors[1] >> shift) & 255u) * wb) / (wa + wb)) << shift;
        return out;
    };
    colors[2] = four ? mix(2, 1) : mix(1, 1);
    colors[3] = four ? mix(1, 2) : 0u;
}

// Alpha of the 16 pixels of a DXT3 (4 bits each) or DXT5 (two end values and 3-bit choices) block.
void block_alpha(ByteView block, bool interpolated, std::uint32_t (&alpha)[16]) {
    const auto bits = block.read<std::uint64_t>(0);
    if (!interpolated) {
        for (int i = 0; i < 16; ++i) alpha[i] = static_cast<std::uint32_t>((bits >> (4 * i)) & 15u) * 17u;
        return;
    }
    std::uint32_t table[8] = {block.data[0], block.data[1], 0, 0, 0, 0, 0, 255};
    const std::uint32_t steps = table[0] > table[1] ? 7 : 5;
    for (std::uint32_t i = 1; i < steps; ++i) table[i + 1] = (table[0] * (steps - i) + table[1] * i) / steps;
    for (int i = 0; i < 16; ++i) alpha[i] = table[(bits >> (16 + 3 * i)) & 7u];
}

// version: 1, 3 or 5.
Image decode_dxt(ByteView data, int width, int height, int version) {
    Image image = blank(width, height);
    const size_t block_size = version == 1 ? 8 : 16;
    size_t offset = 0;
    for (int by = 0; by < height; by += 4) {
        for (int bx = 0; bx < width; bx += 4, offset += block_size) {
            const ByteView block = data.slice(offset, block_size);
            const ByteView color = block.slice(block_size - 8, 8);
            std::uint32_t colors[4];
            color_table(color, version == 1, colors);
            std::uint32_t alpha[16] = {};
            if (version != 1) block_alpha(block, version == 5, alpha);
            const auto choices = color.read<std::uint32_t>(4);
            for (int i = 0; i < 16; ++i) {
                const int x = bx + i % 4, y = by + i / 4;
                if (x >= width || y >= height) continue;
                std::uint32_t pixel = colors[(choices >> (2 * i)) & 3u];
                if (version != 1) pixel = (pixel & 0x00FFFFFFu) | (alpha[i] << 24);
                image.pixels[static_cast<size_t>(y) * width + x] = pixel;
            }
        }
    }
    return image;
}

Image decode_dds(ByteView data) {
    const auto height = static_cast<int>(data.read<std::uint32_t>(12));
    const auto width = static_cast<int>(data.read<std::uint32_t>(16));
    const auto four_cc = data.read<std::uint32_t>(84);
    const ByteView body = data.slice(128, data.size < 128 ? 0 : data.size - 128);
    if (four_cc == 0x31545844u) return decode_dxt(body, width, height, 1);  // "DXT1"
    if (four_cc == 0x33545844u) return decode_dxt(body, width, height, 3);
    if (four_cc == 0x35545844u) return decode_dxt(body, width, height, 5);

    const auto bits = data.read<std::uint32_t>(88);
    if (four_cc != 0 || (bits != 16 && bits != 24 && bits != 32)) throw std::runtime_error("unknown DDS format");
    const Masks masks{data.read<std::uint32_t>(92), data.read<std::uint32_t>(96), data.read<std::uint32_t>(100),
                      (data.read<std::uint32_t>(80) & 1u) ? data.read<std::uint32_t>(104) : 0u};
    Image image = blank(width, height);
    for (size_t i = 0; i < image.pixels.size(); ++i)
        image.pixels[i] = unpack(read_pixel(body, i * (bits / 8), bits / 8), masks);
    return image;
}

struct TgaPalette {
    ByteView entries;
    size_t entry_size = 0;
};

// 16, 24 or 32 bits in the order TGA stores them.
std::uint32_t tga_color(std::uint32_t pixel, size_t bytes) {
    if (bytes == 2) return unpack(pixel, {0x7C00, 0x03E0, 0x001F, 0});
    return bytes == 3 ? 0xFF000000u | pixel : pixel;
}

Image decode_tga(ByteView data, TgaRows rows) {
    const auto id_length = data.read<std::uint8_t>(0);
    const auto has_palette = data.read<std::uint8_t>(1);
    const auto type = data.read<std::uint8_t>(2);
    const size_t palette_count = data.read<std::uint16_t>(5);
    const size_t palette_bits = data.read<std::uint8_t>(7);
    const size_t depth = data.read<std::uint8_t>(16);
    const bool top_down = rows == TgaRows::AsStored || (data.read<std::uint8_t>(17) & 0x20) != 0;
    const bool indexed = type == 1 && has_palette == 1 && depth == 8;
    const bool plain = type == 2 && (depth == 16 || depth == 24 || depth == 32);
    if (!indexed && !plain) throw std::runtime_error("unknown TGA format");

    TgaPalette palette;
    size_t offset = size_t{18} + id_length;
    if (has_palette == 1) {
        palette.entry_size = (palette_bits + 7) / 8;
        if (palette.entry_size < 2 || palette.entry_size > 4) throw std::runtime_error("unknown TGA palette");
        palette.entries = data.slice(offset, palette_count * palette.entry_size);
        offset += palette.entries.size;
    }

    Image image = blank(data.read<std::uint16_t>(12), data.read<std::uint16_t>(14));
    const size_t bytes = (depth + 7) / 8;
    for (int y = 0; y < image.height; ++y) {
        const int target = top_down ? y : image.height - 1 - y;
        for (int x = 0; x < image.width; ++x, offset += bytes) {
            const std::uint32_t pixel = read_pixel(data, offset, bytes);
            image.pixels[static_cast<size_t>(target) * image.width + x] =
                indexed ? tga_color(read_pixel(palette.entries, pixel * palette.entry_size, palette.entry_size),
                                    palette.entry_size)
                        : tga_color(pixel, bytes);
        }
    }
    return image;
}

}  // namespace

Image decode_texture(ByteView data, TgaRows rows) {
    return data.read<std::uint32_t>(0) == 0x20534444u ? decode_dds(data) : decode_tga(data, rows);  // "DDS "
}

}  // namespace fl
