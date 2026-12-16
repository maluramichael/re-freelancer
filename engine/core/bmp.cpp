#include "core/bmp.h"

#include "core/files.h"

#include <fstream>
#include <stdexcept>

namespace fl {
namespace {

void put(Bytes& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

}  // namespace

void write_bmp(const std::string& path, const Image& image) {
    const auto size = static_cast<std::uint32_t>(image.pixels.size() * 4);
    Bytes out;
    out.reserve(size + 54);
    out.push_back('B');
    out.push_back('M');
    put(out, size + 54, 4);
    put(out, 0, 4);
    put(out, 54, 4);  // start of the pixels
    put(out, 40, 4);  // BITMAPINFOHEADER
    put(out, static_cast<std::uint32_t>(image.width), 4);
    put(out, static_cast<std::uint32_t>(-image.height), 4);  // negative: the top row first
    put(out, 1, 2);
    put(out, 32, 2);
    for (int i = 0; i < 6; ++i) put(out, 0, 4);
    for (const std::uint32_t pixel : image.pixels) put(out, pixel, 4);

    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    if (!file.flush()) throw std::runtime_error("cannot write " + path);
}

}  // namespace fl
