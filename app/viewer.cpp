#include "viewer.h"

#include <cstdio>

#ifdef _WIN32
#include <memory>

#include "platform/window.h"
#include "re/background.h"
#include "render/d3d9_renderer.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#endif

namespace fl {

#ifdef _WIN32
namespace {

constexpr char kBackgroundVariable[] = "FREELANCER_BACKGROUND";
constexpr double kTurnPerSecond = 0.5;  // radians

// false for a minimised window: there is nothing to draw on.
bool drawing_area(const Window& window, int& width, int& height) {
    window.client_size(width, height);
    return width > 0 && height > 0;
}

void show(Window& window, D3d9Renderer* d3d9, const Scene& scene) {
    int width = 0, height = 0;
    if (!drawing_area(window, width, height)) return;
    if (d3d9)
        d3d9->draw(scene, width, height);
    else
        window.present(render_software(scene, width, height));
}

}  // namespace

int run_viewer(const Model& model, const MaterialLibrary& materials, const std::string& renderer) {
    Window window("re-freelancer", 1280, 720, re::background_mode(kBackgroundVariable));
    std::unique_ptr<D3d9Renderer> d3d9;
    if (renderer != "gdi") {
        std::string why;
        d3d9 = D3d9Renderer::create(window.handle(), why);
        if (!d3d9) std::printf("drawing with GDI: %s\n", why.c_str());
    }
    const DWORD start = GetTickCount();
    while (window.pump()) {
        const double angle = 0.6 + (GetTickCount() - start) / 1000.0 * kTurnPerSecond;
        int width = 0, height = 0;
        if (drawing_area(window, width, height)) {
            const float aspect = static_cast<float>(width) / static_cast<float>(height);
            show(window, d3d9.get(), show_model(model, materials, static_cast<float>(angle), aspect));
        }
        Sleep(10);
    }
    return 0;
}

void show_error(const char* text) {
    if (!re::background_mode(kBackgroundVariable)) MessageBoxA(nullptr, text, "re-freelancer", MB_OK | MB_ICONERROR);
}
#else
int run_viewer(const Model&, const MaterialLibrary&, const std::string&) {
    std::printf("there is no window on this platform yet, use -shot or -check\n");
    return 1;
}

void show_error(const char*) {}
#endif

}  // namespace fl
