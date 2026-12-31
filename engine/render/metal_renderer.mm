// The Metal renderer. Every frame goes into a texture of its own size, which is then copied into the layer of the
// window, so a picture can be read back without a window. Vertices and indices travel with every frame, textures only
// when they are new or changed.
#include "render/metal_renderer.h"

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <SDL.h>

#include <cstring>
#include <deque>
#include <map>
#include <vector>

#include "render/card_frame.h"
#include "render/metal_shader.h"

namespace fl {
namespace {

constexpr size_t kFramesInFlight = 2;
constexpr int kMaxTexture = 16384;
constexpr size_t kAlign = 256;

PictureSize size_of(id<MTLTexture> target) {
    return {static_cast<int>(target.width), static_cast<int>(target.height)};
}

MTLClearColor clear_color(std::uint32_t argb) {
    return MTLClearColorMake(((argb >> 16) & 255u) / 255.0, ((argb >> 8) & 255u) / 255.0, (argb & 255u) / 255.0, 1);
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
    options.fastMathEnabled = NO;                             // the same order of operations as the software renderer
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
    const size_t vertex_bytes = vertices.arrange(kAlign), index_bytes = indices.arrange(kAlign);
    id<MTLRenderCommandEncoder> encoder = begin(commands, scene, true);
    if (!vertex_bytes) return encoder;
    id<MTLBuffer> data = [device newBufferWithLength:vertex_bytes + index_bytes options:MTLResourceStorageModeShared];
    if (!data) return encoder;
    vertices.copy_to(data.contents);
    indices.copy_to(static_cast<std::uint8_t*>(data.contents) + vertex_bytes);

    bool in_front = false;
    for (const size_t i : draw_order(scene)) {
        const Draw& draw = scene.draws[i];
        if (draw.front && !in_front) {
            [encoder endEncoding];
            encoder = begin(commands, scene, false);
        }
        in_front = in_front || draw.front;
        if (!drawable(draw)) continue;
        id<MTLTexture> picture = texture(draw.texture);
        id<MTLTexture> glow = texture(draw.glow_texture);
        const CardDraw p = params_of(draw, scene, size_of(target), {picture != nil, glow != nil});
        const bool mixed = draw.transparent() || opacity_level(draw.opacity) < 255;
        [encoder setRenderPipelineState:draw.backdrop ? backdrop : mixed ? faded : solid];
        [encoder setDepthStencilState:draw.backdrop || draw.transparent() ? depth_test : depth_write];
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
        CardQuad p{};
        id<MTLTexture> picture = texture(quad.texture);
        if (!place(quad, size_of(target), picture != nil, p)) continue;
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
