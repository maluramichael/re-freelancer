#include "ui/painter.h"

#include <cmath>

namespace fl {

const Image& TextCache::get(const std::string& utf8, int height) {
    const auto key = std::make_pair(utf8, height);
    const auto found = pictures_.find(key);
    if (found != pictures_.end()) return found->second;
    return pictures_[key] = source_(utf8, height);
}

void Painter::fill(const Box& box, std::uint32_t argb) {
    const auto wide = static_cast<float>(width_), high = static_cast<float>(height_);
    scene_.overlay.push_back(
        {box.x / wide, box.y / high, (box.x + box.w) / wide, (box.y + box.h) / high, nullptr, argb});
}

void Painter::picture(const Box& box, const Image& image, std::uint32_t argb) {
    if (image.width <= 0 || image.height <= 0) return;
    fill(box, argb);
    scene_.overlay.back().texture = &image;
}

// Whole pixels: a text between two of them would blur.
void Painter::text(Point at, const std::string& utf8, int size, std::uint32_t argb) {
    const Image& image = texts_.get(utf8, size);
    picture({std::floor(at.x), std::floor(at.y), static_cast<float>(image.width), static_cast<float>(image.height)},
            image, argb);
}

float Painter::text_width(const std::string& utf8, int size) {
    return static_cast<float>(texts_.get(utf8, size).width);
}

}  // namespace fl
