// Draws a scene with Metal on macOS: the counterpart of the Direct3D 9 renderer, with the arithmetic of the software
// renderer in its shader (render/metal_shader.h). Needs an Apple GPU; without one the software renderer draws.
#pragma once
#ifdef __APPLE__
#include <memory>
#include <string>

#include "assets/texture.h"
#include "platform/window.h"
#include "render/card_renderer.h"

namespace fl {

class MetalRenderer final : public CardRenderer {
public:
    // nullptr if there is no fitting device; `why` then says what is missing. A hidden window is fine: the picture is
    // drawn and can be read back, but not shown.
    static std::unique_ptr<MetalRenderer> create(const Window& window, std::string& why);

    ~MetalRenderer() override;
    MetalRenderer(const MetalRenderer&) = delete;
    MetalRenderer& operator=(const MetalRenderer&) = delete;
    MetalRenderer(MetalRenderer&&) = delete;
    MetalRenderer& operator=(MetalRenderer&&) = delete;

    using CardRenderer::draw;
    bool draw(const Scene& scene, int width, int height, Image* picture) override;
    void forget_textures() override;

private:
    struct Device;
    explicit MetalRenderer(std::unique_ptr<Device> device);
    std::unique_ptr<Device> device_;
};

}  // namespace fl
#endif
