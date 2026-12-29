#include "display.h"

#include <cstdio>
#include <utility>

#include "render/soft_renderer.h"
#ifdef _WIN32
#include "render/d3d9_renderer.h"
#elif defined(__APPLE__)
#include "render/metal_renderer.h"
#endif

namespace fl {

Display::Display(int width, int height, bool background, [[maybe_unused]] bool software)
    : window_("re-freelancer", width, height, background) {
    performance().set_allowed(!background);
#ifdef _WIN32
    if (software) return;
    std::string why;
    card_ = D3d9Renderer::create(window_.handle(), why);
    if (!card_) std::printf("drawing with GDI: %s\n", why.c_str());
#elif defined(__APPLE__)
    if (software) return;
    std::string why;
    card_ = MetalRenderer::create(window_, why);
    if (card_)
        window_.use_pixels();
    else
        std::printf("drawing in software: %s\n", why.c_str());
#endif
}

Display::~Display() = default;

bool Display::drawing_area(int& width, int& height) const {
    window_.client_size(width, height);
    return width > 0 && height > 0;
}

void Display::draw(Scene scene, int width, int height) {
    performance_.add_to(scene, width, height);
#if defined(_WIN32) || defined(__APPLE__)
    if (card_) {
        card_->draw(scene, width, height);
        return;
    }
#endif
    window_.present(render_software(scene, width, height, {0, shrink_}));
}

bool Display::capture(const Scene& scene, int width, int height, Image& picture) {
#if defined(_WIN32) || defined(__APPLE__)
    if (card_) return card_->draw(scene, width, height, &picture);
#endif
    picture = render_software(scene, width, height);
    return true;
}

void Display::forget_textures() {
#if defined(_WIN32) || defined(__APPLE__)
    if (card_) card_->forget_textures();
#endif
}

}  // namespace fl
