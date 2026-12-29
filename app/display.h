// The window and what draws into it: Direct3D 9 on Windows and Metal on macOS if there is a device, else the
// software renderer.
#pragma once
#include <memory>
#include <string>

#include "platform/window.h"
#include "render/performance_overlay.h"
#include "render/scene.h"

namespace fl {

class D3d9Renderer;
class MetalRenderer;

class Display {
public:
    // `software` leaves Direct3D 9 and Metal out.
    Display(int width, int height, bool background, bool software);
    ~Display();
    Display(const Display&) = delete;
    Display& operator=(const Display&) = delete;
    Display(Display&&) = delete;
    Display& operator=(Display&&) = delete;

    Window& window() { return window_; }
    // false for a minimised window: there is nothing to draw on.
    bool drawing_area(int& width, int& height) const;
    void draw(Scene scene, int width, int height);
    // The software renderer draws the scene of draw() with half as many pixels each way.
    void set_half_resolution(bool on) { shrink_ = on ? 2 : 1; }
    // Draws as draw() does, at any size, and gives the picture. false while the graphics device is lost.
    bool capture(const Scene& scene, int width, int height, Image& picture);
    // Call it before pictures of an earlier scene are freed.
    void forget_textures();
    // Over the pictures of draw() only. A background run never shows it.
    re::perf::Display& performance() { return performance_.display(); }

private:
    Window window_;
    int shrink_ = 1;
    PerformanceOverlay performance_;  // before card_, which keeps its texture
#ifdef _WIN32
    std::unique_ptr<D3d9Renderer> card_;
#elif defined(__APPLE__)
    std::unique_ptr<MetalRenderer> card_;
#endif
};

}  // namespace fl
