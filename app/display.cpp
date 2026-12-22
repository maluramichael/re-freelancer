#include "display.h"

#include <cstdio>

#include "render/soft_renderer.h"
#ifdef _WIN32
#include "render/d3d9_renderer.h"
#endif

namespace fl {

Display::Display(int width, int height, bool background, [[maybe_unused]] bool software)
    : window_("re-freelancer", width, height, background) {
#ifdef _WIN32
    if (software) return;
    std::string why;
    d3d9_ = D3d9Renderer::create(window_.handle(), why);
    if (!d3d9_) std::printf("drawing with GDI: %s\n", why.c_str());
#endif
}

Display::~Display() = default;

bool Display::drawing_area(int& width, int& height) const {
    window_.client_size(width, height);
    return width > 0 && height > 0;
}

void Display::draw(const Scene& scene, int width, int height) {
#ifdef _WIN32
    if (d3d9_) {
        d3d9_->draw(scene, width, height);
        return;
    }
#endif
    window_.present(render_software(scene, width, height));
}

void Display::forget_textures() {
#ifdef _WIN32
    if (d3d9_) d3d9_->forget_textures();
#endif
}

}  // namespace fl
