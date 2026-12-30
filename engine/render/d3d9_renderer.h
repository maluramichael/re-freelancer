// Draws a scene with the fixed function pipeline of Direct3D 9. d3d9.dll is loaded at run time, so the program also
// starts without it (playbook section 3).
#pragma once
#ifdef _WIN32
#include <d3d9.h>

#include <map>
#include <memory>
#include <string>

#include "assets/texture.h"
#include "render/scene.h"

namespace fl {

class D3d9Renderer {
public:
    // nullptr if there is no Direct3D 9 device; `why` then says what is missing.
    static std::unique_ptr<D3d9Renderer> create(HWND window, std::string& why);

    ~D3d9Renderer();
    D3d9Renderer(const D3d9Renderer&) = delete;
    D3d9Renderer& operator=(const D3d9Renderer&) = delete;
    D3d9Renderer(D3d9Renderer&&) = delete;
    D3d9Renderer& operator=(D3d9Renderer&&) = delete;

    // Draws into a back buffer of the given size and shows it in the window. With `picture` the back buffer is also
    // read back. false while the device is lost. The textures of the scene must live as long as the renderer.
    bool draw(const Scene& scene, int width, int height, Image* picture = nullptr);
    // Forgets all textures. Call it before pictures of an earlier scene are freed.
    void forget_textures();

private:
    D3d9Renderer() = default;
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
