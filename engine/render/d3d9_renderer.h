// Draws a scene with the fixed function pipeline of Direct3D 9. d3d9.dll is loaded at run time, so the program also
// starts without it (playbook section 3).
#pragma once
#ifdef _WIN32
#include <d3d9.h>

#include <map>
#include <memory>
#include <string>

#include "assets/texture.h"
#include "render/card_renderer.h"

namespace fl {

struct D3d9Timings {
    double submit_ms = 0;
    double present_ms = 0;
};

class D3d9Renderer final : public CardRenderer {
public:
    // nullptr if there is no Direct3D 9 device; `why` then says what is missing.
    static std::unique_ptr<D3d9Renderer> create(HWND window, std::string& why);

    ~D3d9Renderer() override;
    D3d9Renderer(const D3d9Renderer&) = delete;
    D3d9Renderer& operator=(const D3d9Renderer&) = delete;
    D3d9Renderer(D3d9Renderer&&) = delete;
    D3d9Renderer& operator=(D3d9Renderer&&) = delete;

    using CardRenderer::draw;
    bool draw(const Scene& scene, int width, int height, Image* picture) override;
    bool draw_timed(const Scene& scene, int width, int height, D3d9Timings& timing);
    void forget_textures() override;

private:
    D3d9Renderer() = default;
    bool render(const Scene& scene, int width, int height, Image* picture, D3d9Timings* timing);
    bool prepare(int width, int height);
    IDirect3DTexture9* texture(const Image* image);
    void set_state(const Scene& scene, int width, int height);
    void set_lighting(const SceneLighting& lighting);
    void set_fog(const Draw& item, const Fog& fog);
    void draw_one(const Draw& item);
    void add_glow(DWORD stage, const Image* image);
    void draw_overlay(const Scene& scene, int width, int height);
    bool read_back(int width, int height, Image& picture);

    HMODULE library_ = nullptr;
    IDirect3D9* direct3d_ = nullptr;
    IDirect3DDevice9* device_ = nullptr;
    D3DPRESENT_PARAMETERS present_{};
    struct Texture {
        IDirect3DTexture9* handle = nullptr;
        unsigned revision = 0;
        int width = 0, height = 0;
    };
    std::map<const Image*, Texture> textures_;  // managed pool: they survive a reset
};

}  // namespace fl
#endif
