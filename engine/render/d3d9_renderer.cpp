#ifdef _WIN32
#include "render/d3d9_renderer.h"

#include <cmath>
#include <cstring>

#include "core/load_trace.h"

namespace fl {
namespace {

using CreateFunction = IDirect3D9*(WINAPI*)(UINT);

constexpr DWORD kVertexFormat = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1;  // fl::Vertex
constexpr DWORD kFlatFormat = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

struct FlatVertex {
    float x, y, z, rhw;
    D3DCOLOR color;
    float u, v;
};

D3DMATRIX to_d3d(const Mat4& m) {
    D3DMATRIX out;
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column) out.m[row][column] = m.m[column][row];  // row vectors there
    return out;
}

D3DCOLORVALUE to_color(std::uint32_t argb) {
    return {static_cast<float>((argb >> 16) & 255u) / 255.0f, static_cast<float>((argb >> 8) & 255u) / 255.0f,
            static_cast<float>(argb & 255u) / 255.0f, 1.0f};
}

void set_blend(IDirect3DDevice9& device, const Draw& draw, std::uint32_t opacity) {
    device.SetRenderState(D3DRS_ALPHABLENDENABLE, opacity < 255 || draw.blend != Blend::None ? TRUE : FALSE);
    const bool adds = draw.blend == Blend::Add;
    D3DBLEND source = adds && draw.backdrop ? D3DBLEND_ONE : D3DBLEND_SRCALPHA;
    D3DBLEND destination = adds ? D3DBLEND_ONE : D3DBLEND_INVSRCALPHA;
    if (draw.blend == Blend::ModulateTwice) {
        source = D3DBLEND_DESTCOLOR;
        destination = D3DBLEND_SRCCOLOR;
    }
    device.SetRenderState(D3DRS_SRCBLEND, source);
    device.SetRenderState(D3DRS_DESTBLEND, destination);
}

template <class T>
void release(T*& object) {
    if (object) object->Release();
    object = nullptr;
}

}  // namespace

std::unique_ptr<D3d9Renderer> D3d9Renderer::create(HWND window, std::string& why) {
    std::unique_ptr<D3d9Renderer> renderer(new D3d9Renderer);
    renderer->library_ = LoadLibraryA("d3d9.dll");
    if (!renderer->library_) {
        why = "d3d9.dll is missing";
        return nullptr;
    }
    const auto make = reinterpret_cast<CreateFunction>(GetProcAddress(renderer->library_, "Direct3DCreate9"));
    renderer->direct3d_ = make ? make(D3D_SDK_VERSION) : nullptr;
    if (!renderer->direct3d_) {
        why = "Direct3D 9 does not start";
        return nullptr;
    }
    D3DPRESENT_PARAMETERS& present = renderer->present_;
    present.Windowed = TRUE;
    present.SwapEffect = D3DSWAPEFFECT_DISCARD;
    present.BackBufferFormat = D3DFMT_UNKNOWN;
    present.BackBufferWidth = present.BackBufferHeight = 16;
    present.EnableAutoDepthStencil = TRUE;
    present.AutoDepthStencilFormat = D3DFMT_D24X8;
    present.hDeviceWindow = window;
    present.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    for (const DWORD processing : {D3DCREATE_HARDWARE_VERTEXPROCESSING, D3DCREATE_SOFTWARE_VERTEXPROCESSING}) {
        // FPU_PRESERVE: otherwise every double computation loses precision.
        if (SUCCEEDED(renderer->direct3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                                        processing | D3DCREATE_FPU_PRESERVE, &present,
                                                        &renderer->device_)))
            return renderer;
    }
    why = "no Direct3D 9 device";
    return nullptr;
}

D3d9Renderer::~D3d9Renderer() {
    forget_textures();
    release(device_);
    release(direct3d_);
    if (library_) FreeLibrary(library_);
}

// Resets the device after a change of size or a loss.
bool D3d9Renderer::prepare(int width, int height) {
    const HRESULT state = device_->TestCooperativeLevel();
    if (state == D3DERR_DEVICELOST) return false;
    const auto w = static_cast<UINT>(width), h = static_cast<UINT>(height);
    if (state == D3D_OK && present_.BackBufferWidth == w && present_.BackBufferHeight == h) return true;
    present_.BackBufferWidth = w;
    present_.BackBufferHeight = h;
    return SUCCEEDED(device_->Reset(&present_));
}

void D3d9Renderer::forget_textures() {
    for (auto& entry : textures_) release(entry.second.handle);
    textures_.clear();
}

IDirect3DTexture9* D3d9Renderer::texture(const Image* image) {
    if (!image || image->width <= 0 || image->height <= 0) return nullptr;
    Texture& entry = textures_[image];
    const bool fits = entry.handle && entry.width == image->width && entry.height == image->height;
    if (fits && entry.revision == image->revision) return entry.handle;
    if (!fits) {
        release(entry.handle);
        if (FAILED(device_->CreateTexture(image->width, image->height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
                                          &entry.handle, nullptr)))
            return entry.handle = nullptr;
        entry.width = image->width;
        entry.height = image->height;
    }
    D3DLOCKED_RECT locked{};
    if (SUCCEEDED(entry.handle->LockRect(0, &locked, nullptr, 0))) {
        for (int y = 0; y < image->height; ++y)
            std::memcpy(static_cast<std::uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
                        image->pixels.data() + static_cast<size_t>(y) * image->width,
                        static_cast<size_t>(image->width) * 4);
        entry.handle->UnlockRect(0);
    }
    entry.revision = image->revision;
    return entry.handle;
}

// The same light and sampling rules as the software renderer.
void D3d9Renderer::set_state(const Scene& scene, int width, int height) {
    Mat4 half_pixel;  // Direct3D 9 has its pixel centres at whole numbers
    half_pixel.m[0][3] = -1.0f / static_cast<float>(width);
    half_pixel.m[1][3] = 1.0f / static_cast<float>(height);
    const D3DMATRIX view = to_d3d(scene.view), projection = to_d3d(half_pixel * scene.projection);
    device_->SetTransform(D3DTS_VIEW, &view);
    device_->SetTransform(D3DTS_PROJECTION, &projection);

    device_->SetRenderState(D3DRS_LIGHTING, TRUE);
    device_->SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
    device_->SetRenderState(D3DRS_COLORVERTEX, FALSE);
    device_->SetRenderState(D3DRS_DITHERENABLE, FALSE);
    device_->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    for (DWORD stage = 0; stage < 3; ++stage) {
        device_->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        device_->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        device_->SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device_->SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device_->SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, 0);  // a vertex has one pair for all textures
    }
    device_->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device_->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESS);

    device_->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    device_->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    device_->SetFVF(kVertexFormat);
}

void D3d9Renderer::set_lighting(const SceneLighting& lighting) {
    const auto level = [](float share) { return static_cast<DWORD>(std::lround(share * 255.0f)); };
    const Vec3 ambient = lighting.ambient;
    device_->SetRenderState(D3DRS_AMBIENT, D3DCOLOR_XRGB(level(ambient.x), level(ambient.y), level(ambient.z)));
    for (size_t i = 0; i < SceneLighting::kMost; ++i) {
        const auto slot = static_cast<DWORD>(i);
        if (i < lighting.count) {
            const SceneLight& from = lighting.lights[i];
            D3DLIGHT9 light{};
            light.Type = from.point ? D3DLIGHT_POINT : D3DLIGHT_DIRECTIONAL;
            light.Diffuse = {from.color.x, from.color.y, from.color.z, 1.0f};
            if (from.point) {
                light.Position = {from.at.x, from.at.y, from.at.z};
                light.Range = from.range;
                light.Attenuation0 = from.fading.x;
                light.Attenuation1 = from.fading.y;
                light.Attenuation2 = from.fading.z;
            } else {
                light.Direction = {-from.at.x, -from.at.y, -from.at.z};
            }
            device_->SetLight(slot, &light);
        }
        device_->LightEnable(slot, i < lighting.count ? TRUE : FALSE);
    }
}

// Vertex fog along the view, as the software renderer has it. The backdrop gets one share of it: a ramp so long that
// the few metres the sky spans do not matter.
void D3d9Renderer::set_fog(const Draw& item, const Fog& fog) {
    const bool on = item.backdrop ? fog.sky > 0 : !item.front && fog.to > fog.from;
    device_->SetRenderState(D3DRS_FOGENABLE, on ? TRUE : FALSE);
    if (!on) return;
    constexpr float kRamp = 1e7f, kSkyAway = 1000;
    const float start = item.backdrop ? kSkyAway - fog.sky * kRamp : fog.from;
    const float end = item.backdrop ? start + kRamp : fog.to;
    device_->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    // what is added to the sky fades to nothing
    device_->SetRenderState(D3DRS_FOGCOLOR, item.blend == Blend::Add ? 0xFF000000u : fog.color);
    DWORD bits = 0;
    std::memcpy(&bits, &start, sizeof(bits));
    device_->SetRenderState(D3DRS_FOGSTART, bits);
    std::memcpy(&bits, &end, sizeof(bits));
    device_->SetRenderState(D3DRS_FOGEND, bits);
}

// The texture that glows is added in the first free stage: a stage behind one that is off does nothing.
void D3d9Renderer::add_glow(DWORD stage, const Image* image) {
    IDirect3DTexture9* handle = texture(image);
    if (!handle) {
        if (stage == 2) device_->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
        return;
    }
    device_->SetTexture(stage, handle);
    device_->SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_ADD);
    device_->SetTextureStageState(stage, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(stage, D3DTSS_COLORARG2, D3DTA_CURRENT);
    device_->SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    device_->SetTextureStageState(stage, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    if (stage == 1) device_->SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
}

// ponytail: the vertices go to the card with every draw. Vertex buffers once whole systems are on screen (wave 3).
void D3d9Renderer::draw_one(const Draw& item) {
    D3DMATERIAL9 material{};
    material.Diffuse = material.Ambient = to_color(item.color);
    material.Emissive = to_color(item.glow);
    device_->SetMaterial(&material);
    device_->SetTexture(0, texture(item.texture));
    // Without a texture the colour alone.
    device_->SetTextureStageState(0, D3DTSS_COLOROP, item.texture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
    device_->SetRenderState(D3DRS_CULLMODE, item.two_sided ? D3DCULL_NONE : D3DCULL_CW);
    // A backdrop has no light (white vertices) and leaves no depth.
    const bool unlit = item.backdrop || item.prelit;
    device_->SetRenderState(D3DRS_LIGHTING, unlit ? FALSE : TRUE);
    // Without light the card ignores the material: its colour comes in as a second stage.
    const bool coloured = unlit && (item.color & 0x00FFFFFFu) != 0x00FFFFFFu;
    // A faded draw takes its alpha from there too; its colours are of use only without light.
    const std::uint32_t opacity = item.backdrop ? 255u : opacity_level(item.coverage());
    device_->SetRenderState(D3DRS_TEXTUREFACTOR, (item.color & 0x00FFFFFFu) | opacity << 24);
    device_->SetTextureStageState(1, D3DTSS_COLOROP, coloured ? D3DTOP_MODULATE : D3DTOP_DISABLE);
    device_->SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
    device_->SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
    device_->SetTextureStageState(1, D3DTSS_ALPHAOP, coloured ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE);
    device_->SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    add_glow(coloured ? 2 : 1, item.backdrop ? nullptr : item.glow_texture);
    device_->SetRenderState(D3DRS_ZWRITEENABLE, item.backdrop || item.transparent() ? FALSE : TRUE);
    set_blend(*device_, item, opacity);
    const bool tex_alpha = item.texture && (item.backdrop || item.transparent());
    const DWORD alpha = item.backdrop ? D3DTA_DIFFUSE : D3DTA_TFACTOR;
    device_->SetTextureStageState(0, D3DTSS_ALPHAOP, tex_alpha ? D3DTOP_MODULATE : D3DTOP_SELECTARG2);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG2, alpha);
    const D3DMATRIX world = to_d3d(item.world);
    // The macro of the SDK casts 256 to the enum.
    device_->SetTransform(D3DTS_WORLD, &world);  // NOLINT(clang-analyzer-optin.core.EnumCastOutOfRange)
    device_->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, static_cast<UINT>(item.vertex_count),
                                    static_cast<UINT>(item.index_count / 3), item.indices, D3DFMT_INDEX16,
                                    item.vertices, sizeof(Vertex));
}

// The flat layer: no light, no depth, alpha blended.
void D3d9Renderer::draw_overlay(const Scene& scene, int width, int height) {
    if (scene.overlay.empty()) return;
    device_->SetRenderState(D3DRS_FOGENABLE, FALSE);
    device_->SetRenderState(D3DRS_LIGHTING, FALSE);
    device_->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device_->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    device_->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    device_->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    device_->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    device_->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    device_->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    device_->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
    device_->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
    device_->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    device_->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    device_->SetFVF(kFlatFormat);
    for (const Quad& quad : scene.overlay) {
        IDirect3DTexture9* picture = texture(quad.texture);
        device_->SetTexture(0, picture);
        const DWORD operation = picture ? D3DTOP_MODULATE : D3DTOP_SELECTARG2;
        device_->SetTextureStageState(0, D3DTSS_COLOROP, operation);
        device_->SetTextureStageState(0, D3DTSS_ALPHAOP, operation);
        // Direct3D 9 has its pixel centres at whole numbers.
        const float left = quad.left * static_cast<float>(width) - 0.5f;
        const float right = quad.right * static_cast<float>(width) - 0.5f;
        const float top = quad.top * static_cast<float>(height) - 0.5f;
        const float bottom = quad.bottom * static_cast<float>(height) - 0.5f;
        const FlatVertex corners[4] = {{left, top, 0, 1, quad.color, 0, 0},
                                       {right, top, 0, 1, quad.color, 1, 0},
                                       {left, bottom, 0, 1, quad.color, 0, 1},
                                       {right, bottom, 0, 1, quad.color, 1, 1}};
        device_->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners, sizeof(FlatVertex));
    }
}

bool D3d9Renderer::read_back(int width, int height, Image& picture) {
    IDirect3DSurface9* target = nullptr;
    IDirect3DSurface9* copy = nullptr;
    D3DSURFACE_DESC description{};
    D3DLOCKED_RECT locked{};
    const bool ok =
        SUCCEEDED(device_->GetRenderTarget(0, &target)) && SUCCEEDED(target->GetDesc(&description)) &&
        (description.Format == D3DFMT_X8R8G8B8 || description.Format == D3DFMT_A8R8G8B8) &&
        SUCCEEDED(device_->CreateOffscreenPlainSurface(description.Width, description.Height, description.Format,
                                                       D3DPOOL_SYSTEMMEM, &copy, nullptr)) &&
        SUCCEEDED(device_->GetRenderTargetData(target, copy)) &&
        SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    if (ok) {
        picture = {width, height, {}};
        picture.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
        for (int y = 0; y < height; ++y) {
            std::uint32_t* row = picture.pixels.data() + static_cast<size_t>(y) * width;
            std::memcpy(row, static_cast<const std::uint8_t*>(locked.pBits) + static_cast<size_t>(y) * locked.Pitch,
                        static_cast<size_t>(width) * 4);
            for (int x = 0; x < width; ++x) row[x] |= 0xFF000000u;
        }
        copy->UnlockRect();
    }
    release(copy);
    release(target);
    return ok;
}

bool D3d9Renderer::draw(const Scene& scene, int width, int height, Image* picture) {
    return render(scene, width, height, picture, nullptr);
}

bool D3d9Renderer::draw_timed(const Scene& scene, int width, int height, D3d9Timings& timing) {
    return render(scene, width, height, nullptr, &timing);
}

bool D3d9Renderer::render(const Scene& scene, int width, int height, Image* picture, D3d9Timings* timing) {
    const auto start = timing ? BenchmarkClock::now() : BenchmarkClock::time_point{};
    if (width <= 0 || height <= 0 || !prepare(width, height)) return false;
    device_->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, scene.background, 1.0f, 0);
    if (FAILED(device_->BeginScene())) return false;
    set_state(scene, width, height);
    bool in_front = false;
    const SceneLighting* lit_by = nullptr;
    for (const size_t i : draw_order(scene)) {
        const Draw& item = scene.draws[i];
        if (item.front && !in_front) device_->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
        in_front = in_front || item.front;
        const SceneLighting& lighting = scene.lightings.at(item.light);
        if (&lighting != lit_by) set_lighting(lighting);
        lit_by = &lighting;
        set_fog(item, scene.fog);
        draw_one(item);
    }
    draw_overlay(scene, width, height);
    const HRESULT ended = device_->EndScene();
    const bool read = !picture || read_back(width, height, *picture);
    const auto submit = timing ? BenchmarkClock::now() : BenchmarkClock::time_point{};
    const HRESULT presented = device_->Present(nullptr, nullptr, nullptr, nullptr);
    if (timing) {
        const auto end = BenchmarkClock::now();
        *timing = {elapsed_ms(start, submit), elapsed_ms(submit, end)};
        return SUCCEEDED(ended) && SUCCEEDED(presented);
    }
    return read;
}

}  // namespace fl
#endif
