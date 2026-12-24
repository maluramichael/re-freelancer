// Draws rectangles and text in pixels into the flat layer of a scene. Where the letters come from is the caller's
// business: the window uses GDI (platform/text.h).
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "render/scene.h"

namespace fl {

using TextSource = std::function<Image(const std::string& utf8, int height)>;

// Keeps every text picture once, so that a renderer can keep its texture. Clear it together with the textures.
class TextCache {
public:
    explicit TextCache(TextSource source) : source_(std::move(source)) {}
    const Image& get(const std::string& utf8, int height);
    size_t size() const { return pictures_.size(); }
    void clear() { pictures_.clear(); }

private:
    TextSource source_;
    std::map<std::pair<std::string, int>, Image> pictures_;
};

// A place on the screen, in pixels: top left corner and size.
struct Box {
    float x, y, w, h;
};

struct Point {
    float x, y;
};

class Painter {
public:
    Painter(Scene& scene, TextCache& texts, int width, int height)
        : scene_(scene), texts_(texts), width_(width), height_(height) {}

    void fill(const Box& box, std::uint32_t argb);
    void picture(const Box& box, const Image& image, std::uint32_t argb = 0xFFFFFFFFu);
    // Top left corner at `at`; `size` is the cell height in pixels.
    void text(Point at, const std::string& utf8, int size, std::uint32_t argb);
    float text_width(const std::string& utf8, int size);

    int width() const { return width_; }
    int height() const { return height_; }

private:
    Scene& scene_;
    TextCache& texts_;
    int width_;
    int height_;
};

// `size`, or as much smaller as the text needs to be no wider than `wide` pixels.
int fitting(Painter& painter, const std::string& text, int size, float wide);

// Breaks at blanks and line ends so that every line fits in `wide` pixels.
std::vector<std::string> wrapped(Painter& painter, const std::string& text, int size, float wide);

}  // namespace fl
