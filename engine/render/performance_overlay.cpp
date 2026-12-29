#include "render/performance_overlay.h"

namespace fl {

void PerformanceOverlay::add_to(Scene& scene, int width, int height) {
    display_.frame();
    const re::perf::Image* shown = display_.image(width, height);
    if (!shown) return;
    const int wide = shown->width * shown->scale, high = shown->height * shown->scale;
    if (shown->revision != revision_ || wide != picture_.width || high != picture_.height) {
        revision_ = shown->revision;
        picture_.width = wide;
        picture_.height = high;
        picture_.pixels.resize(static_cast<size_t>(wide) * static_cast<size_t>(high));
        for (int y = 0; y < high; ++y)
            for (int x = 0; x < wide; ++x)
                picture_.pixels[static_cast<size_t>(y) * wide + x] =
                    shown->pixels[static_cast<size_t>(y / shown->scale) * shown->width + x / shown->scale];
        ++picture_.revision;
    }
    // The top corners leave the first line of the HUD free: the place on the left, the clock on the right.
    const bool top = display_.corner() == re::perf::Corner::TopLeft || display_.corner() == re::perf::Corner::TopRight;
    const int y = shown->y + (top ? height / 24 : 0);
    const auto w = static_cast<float>(width), h = static_cast<float>(height);
    scene.overlay.push_back({static_cast<float>(shown->x) / w, static_cast<float>(y) / h,
                             static_cast<float>(shown->x + wide) / w, static_cast<float>(y + high) / h, &picture_,
                             0xFFFFFFFFu});
}

}  // namespace fl
