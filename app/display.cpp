#include "display.h"

#include <cstdio>
#include <utility>

#include "render/soft_renderer.h"
#ifdef _WIN32
#include "render/d3d9_renderer.h"
#elif defined(__APPLE__)
#include "render/metal_renderer.h"
#else
#include "render/gl_renderer.h"
#endif

namespace fl {
namespace {

Window open_window(int width, int height, [[maybe_unused]] bool background, [[maybe_unused]] bool software) {
    constexpr const char* kTitle = "re-freelancer";
#if defined(_WIN32) || defined(__APPLE__)
    return {kTitle, width, height, background};
#else
    return {kTitle, width, height, software ? Window::Drawing::Pictures : Window::Drawing::OpenGl};
#endif
}

// Null if the card cannot draw, `why` then says what is missing.
std::unique_ptr<CardRenderer> make_card(Window& window, std::string& why) {
#ifdef _WIN32
    return D3d9Renderer::create(window.handle(), why);
#elif defined(__APPLE__)
    std::unique_ptr<CardRenderer> card = MetalRenderer::create(window, why);
    if (card) window.use_pixels();
    return card;
#else
    std::unique_ptr<CardRenderer> card = GlRenderer::create(window, why);
    if (card)
        window.use_pixels();
    else
        window.drop_opengl();
    return card;
#endif
}

}  // namespace

Display::Display(int width, int height, bool background, bool software)
    : window_(open_window(width, height, background, software)) {
    performance().set_allowed(!background);
    if (software) return;
    std::string why;
    card_ = make_card(window_, why);
    if (!card_) std::printf("drawing in software: %s\n", why.c_str());
}

Display::~Display() = default;

bool Display::drawing_area(int& width, int& height) const {
    window_.client_size(width, height);
    return width > 0 && height > 0;
}

void Display::draw(Scene scene, int width, int height) {
    performance_.add_to(scene, width, height);
    if (card_) {
        card_->draw(scene, width, height);
        return;
    }
    window_.present(render_software(scene, width, height, {0, shrink_}));
}

bool Display::capture(const Scene& scene, int width, int height, Image& picture) {
    if (card_) return card_->draw(scene, width, height, &picture);
    picture = render_software(scene, width, height);
    return true;
}

void Display::forget_textures() {
    if (card_) card_->forget_textures();
}

}  // namespace fl
