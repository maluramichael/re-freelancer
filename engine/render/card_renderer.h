// What the renderers of the graphics card have in common: Direct3D 9 (Windows), Metal (macOS) and OpenGL 3.3 (Linux).
#pragma once
#include "assets/texture.h"
#include "render/scene.h"

namespace fl {

class CardRenderer {
public:
    CardRenderer() = default;
    virtual ~CardRenderer() = default;
    CardRenderer(const CardRenderer&) = delete;
    CardRenderer& operator=(const CardRenderer&) = delete;
    CardRenderer(CardRenderer&&) = delete;
    CardRenderer& operator=(CardRenderer&&) = delete;

    // Draws a picture of the given size and shows it in the window. With `picture` it is also read back. false while
    // the device is lost. The textures of the scene must live as long as the renderer.
    virtual bool draw(const Scene& scene, int width, int height, Image* picture) = 0;
    bool draw(const Scene& scene, int width, int height) { return draw(scene, width, height, nullptr); }
    // Forgets all textures. Call it before pictures of an earlier scene are freed.
    virtual void forget_textures() = 0;
};

}  // namespace fl
