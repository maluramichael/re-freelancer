#include "ui/painter.h"

#include <algorithm>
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

int fitting(Painter& painter, const std::string& text, int size, float wide) {
    for (float width = painter.text_width(text, size); size > 1 && width > wide; width = painter.text_width(text, size))
        size = std::max(1, std::min(size - 1, static_cast<int>(static_cast<float>(size) * wide / width)));
    return size;
}

std::vector<std::string> wrapped(Painter& painter, const std::string& text, int size, float wide) {
    std::vector<std::string> lines{""};
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find_first_of(" \n", at), text.size());
        const std::string word = text.substr(at, end - at);
        const std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
        if (!lines.back().empty() && painter.text_width(longer, size) > wide)
            lines.push_back(word);
        else
            lines.back() = longer;
        if (end < text.size() && text[end] == '\n') lines.push_back("");
        at = end + 1;
    }
    return lines;
}

}  // namespace fl
