// The Metal renderer. Every frame goes into a texture of its own size, which is then copied into the layer of the
// window, so a picture can be read back without a window. Vertices and indices travel with every frame, textures only
// when they are new or changed.
#include "render/metal_renderer.h"

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <vector>

#include "render/metal_shader.h"

namespace fl {
namespace {

constexpr size_t kFramesInFlight = 2;
constexpr int kMaxTexture = 16384;
constexpr size_t kAlign = 256;

static_assert(sizeof(Vertex) == 36, "the shader reads Vertex as it lies in memory");

// Both with the layout of their namesakes in the shader.
struct DrawParams {
    float clip[4][4];
    float world[3][4];
    float light_at[SceneLighting::kMost][4];
    float light_color[SceneLighting::kMost][4];
    float light_fading[SceneLighting::kMost][4];
    float ambient[4];
    float color[4];
    float glow[4];
    float fog_color[4];
    float size[4];
    float fog[4];
    std::uint32_t flags[4];
};
struct QuadParams {
    float edges[4];
    float whole[4];
    float color[4];
    float size[4];
};

void put_color(float (&out)[4], std::uint32_t argb) {
    constexpr int kShifts[4] = {16, 8, 0, 24};
    for (int i = 0; i < 4; ++i) out[i] = static_cast<float>((argb >> kShifts[i]) & 255u);
}

MTLClearColor clear_color(std::uint32_t argb) {
    return MTLClearColorMake(((argb >> 16) & 255u) / 255.0, ((argb >> 8) & 255u) / 255.0, (argb & 255u) / 255.0, 1);
}

// A stretch of memory that draws point into, and where it lies in the buffer of the frame.
struct Range {
    const std::uint8_t* begin = nullptr;
    const std::uint8_t* end = nullptr;
    size_t offset = 0;
};

// Many draws share one mesh and point into it at different places: what overlaps is copied once.
class FrameData {
public:
    void add(const void* data, size_t bytes) {
        const auto* begin = static_cast<const std::uint8_t*>(data);
        if (bytes) ranges_.push_back({begin, begin + bytes, 0});
    }
    // Joins the ranges and gives every one its place. Returns the size of all.
    size_t arrange() {
        std::sort(ranges_.begin(), ranges_.end(), [](const Range& a, const Range& b) { return a.begin < b.begin; });
        std::vector<Range> joined;
        for (const Range& range : ranges_) {
            if (!joined.empty() && range.begin < joined.back().end)
                joined.back().end = std::max(joined.back().end, range.end);
            else
                joined.push_back(range);
        }
        ranges_.swap(joined);
        size_t size = 0;
        for (Range& range : ranges_) {
            range.offset = size;
            size += (static_cast<size_t>(range.end - range.begin) + kAlign - 1) / kAlign * kAlign;
        }
        return size;
    }
    void copy_to(void* buffer) const {
        for (const Range& range : ranges_)
            std::memcpy(static_cast<std::uint8_t*>(buffer) + range.offset, range.begin,
                        static_cast<size_t>(range.end - range.begin));
    }
    size_t offset_of(const void* data) const {
        const auto* at = static_cast<const std::uint8_t*>(data);
        const auto after = std::upper_bound(ranges_.begin(), ranges_.end(), at,
                                            [](const std::uint8_t* p, const Range& range) { return p < range.begin; });
        const Range& range = *(after - 1);
        return range.offset + static_cast<size_t>(at - range.begin);
    }

private:
    std::vector<Range> ranges_;
};

bool drawable(const Draw& draw) {
    return draw.index_count >= 3 && draw.vertex_count > 0;
}

void put_vector(float (&out)[4], Vec3 value, float last) {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
    out[3] = last;
}

void put_lighting(DrawParams& p, const SceneLighting& lighting) {
    put_vector(p.ambient, in_8_bit(lighting.ambient), static_cast<float>(lighting.count));
    for (size_t i = 0; i < lighting.count; ++i) {
        const SceneLight& light = lighting.lights[i];
        put_vector(p.light_at[i], light.at, light.point ? 1.0f : 0.0f);
        put_vector(p.light_color[i], light.color, light.range);
        put_vector(p.light_fading[i], light.fading, 0);
    }
}

DrawParams params_of(const Draw& draw, const Scene& scene, int width, int height, bool textured, bool glows) {
    DrawParams p{};
    const Mat4 clip = clip_matrix(scene.projection, scene.view, draw.world);
    std::memcpy(p.clip, clip.m, sizeof(p.clip));
    std::memcpy(p.world, draw.world.m, sizeof(p.world));
    put_lighting(p, scene.lightings.at(draw.light));
    put_color(p.color, draw.color);
    put_color(p.glow, draw.glow);
    p.glow[3] = glows ? 1.0f : 0.0f;
    put_color(p.fog_color, scene.fog.color);
    p.size[0] = static_cast<float>(width);
    p.size[1] = static_cast<float>(height);
    p.size[2] = scene.fog.sky;
    p.fog[0] = scene.fog.from;
    p.fog[1] = scene.fog.to;
    p.fog[2] = static_cast<float>(opacity_level(draw.opacity));
    p.flags[0] = textured;
    p.flags[1] = draw.backdrop || draw.prelit;
    p.flags[2] = !draw.backdrop && !draw.front && scene.fog.to > scene.fog.from;
    p.flags[3] = static_cast<std::uint32_t>(draw.blend);
    return p;
}

// false if no pixel centre lies inside.
bool place(const Quad& quad, int width, int height, QuadParams& p) {
    const float w = static_cast<float>(width), h = static_cast<float>(height);
    const float edges[4] = {quad.left * w, quad.top * h, quad.right * w, quad.bottom * h};
    if (edges[2] <= edges[0] || edges[3] <= edges[1]) return false;
    for (int i = 0; i < 4; ++i) {
        p.edges[i] = edges[i];
        p.whole[i] = std::clamp(std::ceil(edges[i] - 0.5f), 0.0f, i % 2 ? h : w);
    }
    put_color(p.color, quad.color);
    p.size[0] = w;
    p.size[1] = h;
    return p.whole[2] > p.whole[0] && p.whole[3] > p.whole[1];
}

}  // namespace

struct MetalRenderer::Device {
    struct Texture {
        id<MTLTexture> handle = nil;
        unsigned revision = 0;
        int width = 0, height = 0;
    };

    SDL_Window* window = nullptr;
    CAMetalLayer* layer = nil;  // nil: nothing is shown
    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    id<MTLRenderPipelineState> solid = nil, faded = nil, backdrop = nil, flat = nil;
    id<MTLDepthStencilState> depth_write = nil, depth_test = nil, depth_off = nil;
    id<MTLTexture> target = nil, depth = nil, white = nil;
    std::map<const Image*, Texture> textures;
    std::deque<id<MTLCommandBuffer>> in_flight;

    std::string start();
    id<MTLRenderPipelineState> pipeline(id<MTLLibrary> library, NSString* vertices, NSString* pixels, NSError** why);
    id<MTLDepthStencilState> depth_state(MTLCompareFunction compare, bool write);
    id<MTLTexture> make_texture(MTLPixelFormat format, int width, int height, MTLTextureUsage usage);
    bool resize(int width, int height);
    void update(const Image* image, id<MTLBlitCommandEncoder> copy);
    void update_textures(const Scene& scene, id<MTLCommandBuffer> commands);
    id<MTLTexture> texture(const Image* image) const;
    id<MTLRenderCommandEncoder> begin(id<MTLCommandBuffer> commands, const Scene& scene, bool first);
    id<MTLRenderCommandEncoder> draw_world(id<MTLCommandBuffer> commands, const Scene& scene);
    void draw_overlay(id<MTLRenderCommandEncoder> encoder, const Scene& scene);
    id<MTLBuffer> read_back(id<MTLCommandBuffer> commands);
    void show(id<MTLCommandBuffer> commands);
    bool wait(size_t most);
};

// Empty if everything is there, else what is missing.
std::string MetalRenderer::Device::start() {
    device = layer && layer.device ? layer.device : MTLCreateSystemDefaultDevice();
    if (!device) return "no Metal device";
    if (![device supportsFamily:MTLGPUFamilyApple1]) return "not an Apple GPU";
    queue = [device newCommandQueue];
    MTLCompileOptions* options = [MTLCompileOptions new];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"  // its successor needs macOS 15
    options.fastMathEnabled = NO;  // the same order of operations as the software renderer
#pragma clang diagnostic pop
    NSError* why = nil;
    id<MTLLibrary> library = [device newLibraryWithSource:@(kMetalShader) options:options error:&why];
    if (library) {
        solid = pipeline(library, @"scene_vertex", @"solid_fragment", &why);
        faded = pipeline(library, @"scene_vertex", @"faded_fragment", &why);
        backdrop = pipeline(library, @"scene_vertex", @"backdrop_fragment", &why);
        flat = pipeline(library, @"quad_vertex", @"quad_fragment", &why);
    }
    if (!queue || !solid || !faded || !backdrop || !flat)
        return std::string("shader: ") + (why ? why.localizedDescription.UTF8String : "unknown error");
    depth_write = depth_state(MTLCompareFunctionLess, true);
    depth_test = depth_state(MTLCompareFunctionLess, false);
    depth_off = depth_state(MTLCompareFunctionAlways, false);
    white = make_texture(MTLPixelFormatBGRA8Unorm, 1, 1, MTLTextureUsageShaderRead);
    if (layer) {
        layer.device = device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.framebufferOnly = NO;  // the picture is copied into it
    }
    return {};
}

id<MTLRenderPipelineState> MetalRenderer::Device::pipeline(id<MTLLibrary> library, NSString* vertices, NSString* pixels,
                                                           NSError** why) {
    MTLRenderPipelineDescriptor* d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = [library newFunctionWithName:vertices];
    d.fragmentFunction = [library newFunctionWithName:pixels];
    d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    return [device newRenderPipelineStateWithDescriptor:d error:why];
}

id<MTLDepthStencilState> MetalRenderer::Device::depth_state(MTLCompareFunction compare, bool write) {
    MTLDepthStencilDescriptor* d = [MTLDepthStencilDescriptor new];
    d.depthCompareFunction = compare;
    d.depthWriteEnabled = write;
    return [device newDepthStencilStateWithDescriptor:d];
}

id<MTLTexture> MetalRenderer::Device::make_texture(MTLPixelFormat format, int width, int height,
                                                   MTLTextureUsage usage) {
    MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                                 width:static_cast<NSUInteger>(width)
                                                                                height:static_cast<NSUInteger>(height)
                                                                             mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = usage;
    return [device newTextureWithDescriptor:d];
}

bool MetalRenderer::Device::resize(int width, int height) {
    if (width <= 0 || height <= 0 || width > kMaxTexture || height > kMaxTexture) return false;
    if (target && target.width == static_cast<NSUInteger>(width) && target.height == static_cast<NSUInteger>(height))
        return true;
    target = make_texture(MTLPixelFormatBGRA8Unorm, width, height, MTLTextureUsageRenderTarget);
    depth = make_texture(MTLPixelFormatDepth32Float, width, height, MTLTextureUsageRenderTarget);
    return target && depth;
}

// The GPU works later than the code runs, so new contents travel through a copy in the commands of the frame.
void MetalRenderer::Device::update(const Image* image, id<MTLBlitCommandEncoder> copy) {
    if (!image || image->width <= 0 || image->height <= 0) return;
    if (image->width > kMaxTexture || image->height > kMaxTexture) return;
    Texture& entry = textures[image];
    const bool fits = entry.handle && entry.width == image->width && entry.height == image->height;
    if (fits && entry.revision == image->revision) return;
    if (!fits)
        entry.handle = make_texture(MTLPixelFormatBGRA8Unorm, image->width, image->height, MTLTextureUsageShaderRead);
    entry.width = image->width;
    entry.height = image->height;
    entry.revision = image->revision;
    const NSUInteger row = static_cast<NSUInteger>(image->width) * 4;
    id<MTLBuffer> pixels = [device newBufferWithBytes:image->pixels.data()
                                               length:row * static_cast<NSUInteger>(image->height)
                                              options:MTLResourceStorageModeShared];
    if (!entry.handle || !pixels) {
        entry.handle = nil;
        return;
    }
    [copy copyFromBuffer:pixels
               sourceOffset:0
          sourceBytesPerRow:row
        sourceBytesPerImage:pixels.length
                 sourceSize:MTLSizeMake(entry.handle.width, entry.handle.height, 1)
                  toTexture:entry.handle
           destinationSlice:0
           destinationLevel:0
          destinationOrigin:MTLOriginMake(0, 0, 0)];
}

void MetalRenderer::Device::update_textures(const Scene& scene, id<MTLCommandBuffer> commands) {
    id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
    for (const Draw& draw : scene.draws) {
        update(draw.texture, copy);
        update(draw.glow_texture, copy);
    }
    for (const Quad& quad : scene.overlay) update(quad.texture, copy);
    [copy endEncoding];
}

id<MTLTexture> MetalRenderer::Device::texture(const Image* image) const {
    const auto found = textures.find(image);
    return found == textures.end() ? nil : found->second.handle;
}

// A pass over the picture. The first one clears it, every one starts with an empty depth.
id<MTLRenderCommandEncoder> MetalRenderer::Device::begin(id<MTLCommandBuffer> commands, const Scene& scene,
                                                         bool first) {
    MTLRenderPassDescriptor* d = [MTLRenderPassDescriptor renderPassDescriptor];
    d.colorAttachments[0].texture = target;
    d.colorAttachments[0].loadAction = first ? MTLLoadActionClear : MTLLoadActionLoad;
    d.colorAttachments[0].storeAction = MTLStoreActionStore;
    d.colorAttachments[0].clearColor = clear_color(scene.background);
    d.depthAttachment.texture = depth;
    d.depthAttachment.loadAction = MTLLoadActionClear;
    d.depthAttachment.storeAction = MTLStoreActionDontCare;
    d.depthAttachment.clearDepth = 1;
    id<MTLRenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:d];
    [encoder setFrontFacingWinding:MTLWindingCounterClockwise];
    return encoder;
}

id<MTLRenderCommandEncoder> MetalRenderer::Device::draw_world(id<MTLCommandBuffer> commands, const Scene& scene) {
    FrameData vertices, indices;
    for (const Draw& draw : scene.draws) {
        if (!drawable(draw)) continue;
        vertices.add(draw.vertices, draw.vertex_count * sizeof(Vertex));
        indices.add(draw.indices, draw.index_count * sizeof(std::uint16_t));
    }
    const size_t vertex_bytes = vertices.arrange(), index_bytes = indices.arrange();
    id<MTLRenderCommandEncoder> encoder = begin(commands, scene, true);
    if (!vertex_bytes) return encoder;
    id<MTLBuffer> data = [device newBufferWithLength:vertex_bytes + index_bytes options:MTLResourceStorageModeShared];
    if (!data) return encoder;
    vertices.copy_to(data.contents);
    indices.copy_to(static_cast<std::uint8_t*>(data.contents) + vertex_bytes);

    bool in_front = false;
    for (const Draw& draw : scene.draws) {
        if (draw.front && !in_front) {
            [encoder endEncoding];
            encoder = begin(commands, scene, false);
        }
        in_front = in_front || draw.front;
        if (!drawable(draw)) continue;
        id<MTLTexture> picture = texture(draw.texture);
        id<MTLTexture> glow = texture(draw.glow_texture);
        const DrawParams p = params_of(draw, scene, static_cast<int>(target.width),
                                       static_cast<int>(target.height), picture != nil, glow != nil);
        const bool mixed = opacity_level(draw.opacity) < 255;
        [encoder setRenderPipelineState:draw.backdrop ? backdrop : mixed ? faded : solid];
        [encoder setDepthStencilState:draw.backdrop ? depth_test : depth_write];
        [encoder setCullMode:draw.two_sided ? MTLCullModeNone : MTLCullModeBack];
        [encoder setVertexBuffer:data offset:vertices.offset_of(draw.vertices) atIndex:0];
        [encoder setVertexBytes:&p length:sizeof(p) atIndex:1];
        [encoder setFragmentBytes:&p length:sizeof(p) atIndex:1];
        [encoder setFragmentTexture:picture ? picture : white atIndex:0];
        [encoder setFragmentTexture:glow ? glow : white atIndex:1];
        [encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:draw.index_count / 3 * 3
                             indexType:MTLIndexTypeUInt16
                           indexBuffer:data
                     indexBufferOffset:vertex_bytes + indices.offset_of(draw.indices)];
    }
    return encoder;
}

// The flat layer: no light, no depth, alpha blended.
void MetalRenderer::Device::draw_overlay(id<MTLRenderCommandEncoder> encoder, const Scene& scene) {
    [encoder setRenderPipelineState:flat];
    [encoder setDepthStencilState:depth_off];
    [encoder setCullMode:MTLCullModeNone];
    for (const Quad& quad : scene.overlay) {
        QuadParams p{};
        if (!place(quad, static_cast<int>(target.width), static_cast<int>(target.height), p)) continue;
        id<MTLTexture> picture = texture(quad.texture);
        p.size[2] = picture ? 1 : 0;
        [encoder setVertexBytes:&p length:sizeof(p) atIndex:1];
        [encoder setFragmentBytes:&p length:sizeof(p) atIndex:1];
        [encoder setFragmentTexture:picture ? picture : white atIndex:0];
        [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
    }
}

id<MTLBuffer> MetalRenderer::Device::read_back(id<MTLCommandBuffer> commands) {
    const NSUInteger row = target.width * 4;
    id<MTLBuffer> pixels = [device newBufferWithLength:row * target.height options:MTLResourceStorageModeShared];
    if (!pixels) return nil;
    id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
    [copy copyFromTexture:target
                     sourceSlice:0
                     sourceLevel:0
                    sourceOrigin:MTLOriginMake(0, 0, 0)
                      sourceSize:MTLSizeMake(target.width, target.height, 1)
                        toBuffer:pixels
               destinationOffset:0
          destinationBytesPerRow:row
        destinationBytesPerImage:pixels.length];
    [copy endEncoding];
    return pixels;
}

void MetalRenderer::Device::show(id<MTLCommandBuffer> commands) {
    // A window that cannot be seen gives no drawable, asking for one would only wait for the time limit.
    if (!layer || SDL_GetWindowFlags(window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) return;
    layer.drawableSize = CGSizeMake(static_cast<CGFloat>(target.width), static_cast<CGFloat>(target.height));
    id<CAMetalDrawable> next = [layer nextDrawable];
    if (!next || next.texture.width != target.width || next.texture.height != target.height) return;
    id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
    [copy copyFromTexture:target toTexture:next.texture];
    [copy endEncoding];
    [commands presentDrawable:next];
}

// Until at most `most` frames are on their way. false if one of the others failed.
bool MetalRenderer::Device::wait(size_t most) {
    bool ok = true;
    while (in_flight.size() > most) {
        [in_flight.front() waitUntilCompleted];
        ok = ok && in_flight.front().status == MTLCommandBufferStatusCompleted;
        in_flight.pop_front();
    }
    return ok;
}

MetalRenderer::MetalRenderer(std::unique_ptr<Device> device) : device_(std::move(device)) {}

MetalRenderer::~MetalRenderer() {
    @autoreleasepool {
        device_->wait(0);
        device_.reset();
    }
}

std::unique_ptr<MetalRenderer> MetalRenderer::create(const Window& window, std::string& why) {
    @autoreleasepool {
        auto device = std::make_unique<Device>();
        device->window = static_cast<SDL_Window*>(window.native_handle());
        if (!(SDL_GetWindowFlags(device->window) & SDL_WINDOW_HIDDEN)) {
            // SDL's own renderer, which shows the software picture, already has a Metal layer in the window.
            SDL_Renderer* sdl = SDL_GetRenderer(device->window);
            device->layer = sdl ? (__bridge CAMetalLayer*)SDL_RenderGetMetalLayer(sdl) : nil;
            if (!device->layer) {
                why = "the window has no Metal layer";
                return nullptr;
            }
        }
        why = device->start();
        if (!why.empty()) return nullptr;
        return std::unique_ptr<MetalRenderer>(new MetalRenderer(std::move(device)));
    }
}

bool MetalRenderer::draw(const Scene& scene, int width, int height, Image* picture) {
    @autoreleasepool {
        Device& d = *device_;
        if (!d.resize(width, height)) return false;
        id<MTLCommandBuffer> commands = [d.queue commandBuffer];
        d.update_textures(scene, commands);
        id<MTLRenderCommandEncoder> encoder = d.draw_world(commands, scene);
        d.draw_overlay(encoder, scene);
        [encoder endEncoding];
        id<MTLBuffer> pixels = picture ? d.read_back(commands) : nil;
        d.show(commands);
        [commands commit];
        d.in_flight.push_back(commands);
        const bool ok = d.wait(picture ? 0 : kFramesInFlight);
        if (!picture) return ok;
        if (!ok || !pixels) return false;
        *picture = {width, height, {}};
        picture->pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
        std::memcpy(picture->pixels.data(), pixels.contents, pixels.length);
        return true;
    }
}

void MetalRenderer::forget_textures() {
    @autoreleasepool {
        device_->textures.clear();  // a frame on its way keeps its own alive
    }
}

}  // namespace fl
