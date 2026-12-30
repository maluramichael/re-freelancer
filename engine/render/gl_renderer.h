// Draws a scene with OpenGL 3.3 core on Linux: the counterpart of the Direct3D 9 renderer, with the arithmetic of the
// software renderer in its shaders (render/gl_shader.h). macOS builds it for the tests only, it draws with Metal there.
#pragma once
#ifndef _WIN32
#include <memory>
#include <string>

#include "assets/texture.h"
#include "platform/window.h"
#include "render/card_renderer.h"

namespace fl {

class GlRenderer final : public CardRenderer {
public:
    // A driver that draws on the processor (llvmpipe) is many times slower than the software renderer: only for tests.
    enum class Driver { CardOnly, Any };

    // nullptr if the window has no OpenGL or the driver does not fit; `why` then says what is missing. A hidden window
    // is fine: the picture is drawn and can be read back, but not shown. The window has to outlive the renderer.
    static std::unique_ptr<GlRenderer> create(Window& window, std::string& why, Driver driver = Driver::CardOnly);

    ~GlRenderer() override;
    GlRenderer(const GlRenderer&) = delete;
    GlRenderer& operator=(const GlRenderer&) = delete;
    GlRenderer(GlRenderer&&) = delete;
    GlRenderer& operator=(GlRenderer&&) = delete;

    using CardRenderer::draw;
    bool draw(const Scene& scene, int width, int height, Image* picture) override;
    void forget_textures() override;

private:
    struct Device;
    explicit GlRenderer(std::unique_ptr<Device> device);
    std::unique_ptr<Device> device_;
};

}  // namespace fl
#endif
