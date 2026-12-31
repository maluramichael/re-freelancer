// The OpenGL renderer. Every frame goes into a framebuffer object of its own size, which is then copied into the
// window, so a picture can be read back without a visible window. Vertices, indices and the numbers of the draws travel
// with every frame, textures only when they are new or changed.
#include "render/gl_renderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

#include "re/gl/api.h"
#include "re/gl/frame.h"
#include "re/gl/program.h"
#include "re/gl/stream_buffer.h"
#include "re/sdl/window.h"
#include "render/card_frame.h"
#include "render/gl_shader.h"

namespace fl {
namespace {

using namespace re::gl;

constexpr GLint kPictureUnit = 0, kGlowUnit = 1;
constexpr GLuint kParamsBlock = 0;
constexpr GLsizei kStride = sizeof(Vertex);

const void* offset(size_t bytes) {
    return reinterpret_cast<const void*>(bytes);  // NOLINT(performance-no-int-to-ptr): how OpenGL takes it
}

class Texture {
public:
    explicit Texture(const Api& gl) : gl_(gl) { gl_.glGenTextures(1, &id_); }
    ~Texture() { gl_.glDeleteTextures(1, &id_); }
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&&) = delete;
    Texture& operator=(Texture&&) = delete;

    void bind(GLint unit) const {
        gl_.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        gl_.glBindTexture(GL_TEXTURE_2D, id_);
    }
    // Leaves it bound to the first unit.
    void fill(const Image& image) {
        bind(kPictureUnit);
        // Whole numbers are not blended by the sampler, a texture without this has no picture.
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gl_.glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_R32UI), image.width, image.height, 0, GL_RED_INTEGER,
                         GL_UNSIGNED_INT, image.pixels.data());
        revision_ = image.revision;
    }
    unsigned revision() const { return revision_; }

private:
    const Api& gl_;
    GLuint id_ = 0;
    unsigned revision_ = 0;
};

class VertexArray {
public:
    explicit VertexArray(const Api& gl) : gl_(gl) { gl_.glGenVertexArrays(1, &id_); }
    ~VertexArray() { gl_.glDeleteVertexArrays(1, &id_); }
    VertexArray(const VertexArray&) = delete;
    VertexArray& operator=(const VertexArray&) = delete;
    VertexArray(VertexArray&&) = delete;
    VertexArray& operator=(VertexArray&&) = delete;
    void bind() const { gl_.glBindVertexArray(id_); }

private:
    const Api& gl_;
    GLuint id_ = 0;
};

GLint number_of(const Api& gl, GLenum name) {
    GLint value = 0;
    gl.glGetIntegerv(name, &value);
    return value;
}

std::string card_name(const Api& gl) {
    const GLubyte* name = gl.glGetString(GL_RENDERER);
    return name ? reinterpret_cast<const char*>(name) : "";
}

bool draws_on_the_processor(const std::string& card) {
    return card.find("llvmpipe") != std::string::npos || card.find("softpipe") != std::string::npos;
}

size_t rounded_up(size_t bytes, size_t step) {
    return (bytes + step - 1) / step * step;
}

// The programs, apart from the rest: a shader that does not compile has a reason of its own.
struct Programs {
    Program solid, backdrop, flat;
    GLint quad = -1;

    explicit Programs(const Api& gl)
        : solid(gl, "solid", std::string(kGlDrawBlock) + kGlSceneVertex,
                std::string(kGlDrawBlock) + kGlSample + kGlShade + kGlSolidPixel),
          backdrop(gl, "backdrop", std::string(kGlDrawBlock) + kGlSceneVertex,
                   std::string(kGlDrawBlock) + kGlSample + kGlShade + kGlBackdropPixel),
          flat(gl, "flat", std::string(kGlQuadBlock) + kGlQuadVertex,
               std::string(kGlQuadBlock) + kGlSample + kGlQuadPixel),
          quad(flat.uniform("quad")) {
        for (const Program* program : {&solid, &backdrop, &flat}) {
            program->use();
            gl.glUniform1i(program->uniform("picture"), kPictureUnit);
            gl.glUniform1i(program->uniform("glow_picture"), kGlowUnit);
        }
        if (!solid.bind_block("Params", kParamsBlock) || !backdrop.bind_block("Params", kParamsBlock))
            throw std::runtime_error("no block for the numbers of a draw");
    }
};

}  // namespace

struct GlRenderer::Device {
    re::sdl::Window& window;
    const Api gl;
    const Programs programs{gl};
    Frame frame{gl, 1, 1};
    // A few frames of a flight; they grow.
    StreamBuffer vertices{gl, size_t{16} << 20}, indices{gl, size_t{4} << 20}, params{gl, size_t{4} << 20};
    const VertexArray scene_array{gl}, no_array{gl};
    std::map<const Image*, Texture> textures;
    std::vector<std::uint8_t> staging;
    const GLint most = std::min(number_of(gl, GL_MAX_TEXTURE_SIZE), number_of(gl, GL_MAX_RENDERBUFFER_SIZE));
    const size_t block_step = static_cast<size_t>(number_of(gl, GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT));

    Texture white{gl};  // for a draw without a picture: drivers complain about a sampler that has none

    explicit Device(re::sdl::Window& shown) : window(shown) {
        white.fill({1, 1, {0xFFFFFFFFu}});
        set_up_arrays();
    }
    void set_up_arrays() const;
    void update(const Image* image);
    void update_textures(const Scene& scene);
    const Texture* texture(const Image* image) const;
    size_t send(const FrameData& data, size_t bytes, StreamBuffer& to, size_t alignment);
    size_t send_params(const Scene& scene);
    void clear(const Scene& scene) const;
    void set_state(const Draw& draw) const;
    void bind(const Image* image, GLint unit) const;
    void draw_world(const Scene& scene);
    void draw_overlay(const Scene& scene) const;
};

void GlRenderer::Device::set_up_arrays() const {
    scene_array.bind();
    gl.glBindBuffer(GL_ARRAY_BUFFER, vertices.id());
    gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indices.id());
    for (GLuint at = 0; at < 4; ++at) gl.glEnableVertexAttribArray(at);
    gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kStride, offset(offsetof(Vertex, position)));
    gl.glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, kStride, offset(offsetof(Vertex, normal)));
    gl.glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, kStride, offset(offsetof(Vertex, color)));
    gl.glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, kStride, offset(offsetof(Vertex, u)));
}

void GlRenderer::Device::update(const Image* image) {
    if (!image || image->width <= 0 || image->height <= 0 || image->width > most || image->height > most) return;
    const auto [entry, added] = textures.try_emplace(image, gl);
    if (added || entry->second.revision() != image->revision) entry->second.fill(*image);
}

void GlRenderer::Device::update_textures(const Scene& scene) {
    for (const Draw& draw : scene.draws) {
        update(draw.texture);
        update(draw.glow_texture);
    }
    for (const Quad& quad : scene.overlay) update(quad.texture);
}

const Texture* GlRenderer::Device::texture(const Image* image) const {
    const auto found = textures.find(image);
    return found == textures.end() ? nullptr : &found->second;
}

// Returns where the data begins in the buffer.
size_t GlRenderer::Device::send(const FrameData& data, size_t bytes, StreamBuffer& to, size_t alignment) {
    staging.resize(bytes);
    data.copy_to(staging.data());
    return to.append(staging.data(), bytes, alignment);
}

// The numbers of all draws in one piece, `step` bytes apart: binding a part is cheaper than sending each by itself.
size_t GlRenderer::Device::send_params(const Scene& scene) {
    const size_t step = rounded_up(sizeof(CardDraw), block_step);
    staging.assign(scene.draws.size() * step, 0);
    for (size_t i = 0; i < scene.draws.size(); ++i) {
        const Draw& draw = scene.draws[i];
        if (!drawable(draw)) continue;
        const CardDraw p = params_of(draw, scene, {frame.width(), frame.height()},
                                     {texture(draw.texture) != nullptr, texture(draw.glow_texture) != nullptr});
        std::memcpy(&staging[i * step], &p, sizeof(p));
    }
    return params.append(staging.data(), staging.size(), block_step);
}

void GlRenderer::Device::clear(const Scene& scene) const {
    const auto channel = [&scene](int shift) {
        return static_cast<float>((scene.background >> shift) & 255u) / 255.0f;
    };
    gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.glDepthMask(GL_TRUE);
    gl.glClearColor(channel(16), channel(8), channel(0), 1);
    gl.glClearDepth(1);
    gl.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);  // the picture stays opaque
}

void GlRenderer::Device::set_state(const Draw& draw) const {
    (draw.backdrop ? programs.backdrop : programs.solid).use();
    gl.glDepthMask(draw.backdrop || draw.transparent() ? GL_FALSE : GL_TRUE);
    const auto turn = [this](GLenum what, bool on) { on ? gl.glEnable(what) : gl.glDisable(what); };
    turn(GL_CULL_FACE, !draw.two_sided);
    turn(GL_BLEND, draw.blend != Blend::None || (!draw.backdrop && opacity_level(draw.opacity) < 255));
    if (draw.blend == Blend::Add)
        gl.glBlendFunc(draw.backdrop ? GL_ONE : GL_SRC_ALPHA, GL_ONE);
    else if (draw.blend == Blend::ModulateTwice)
        gl.glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
    else
        gl.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void GlRenderer::Device::bind(const Image* image, GLint unit) const {
    const Texture* found = texture(image);
    (found ? *found : white).bind(unit);
}

void GlRenderer::Device::draw_world(const Scene& scene) {
    FrameData corners, order;
    for (const Draw& draw : scene.draws) {
        if (!drawable(draw)) continue;
        corners.add(draw.vertices, draw.vertex_count * sizeof(Vertex));
        order.add(draw.indices, draw.index_count * sizeof(std::uint16_t));
    }
    const size_t corner_bytes = corners.arrange(sizeof(Vertex)), order_bytes = order.arrange(sizeof(std::uint16_t));
    if (!corner_bytes) return;
    const size_t corners_at = send(corners, corner_bytes, vertices, sizeof(Vertex));
    const size_t order_at = send(order, order_bytes, indices, sizeof(std::uint16_t));
    const size_t params_at = send_params(scene), step = rounded_up(sizeof(CardDraw), block_step);

    scene_array.bind();
    gl.glEnable(GL_DEPTH_TEST);
    gl.glDepthFunc(GL_LESS);
    gl.glCullFace(GL_BACK);
    gl.glFrontFace(GL_CW);  // counter-clockwise in the picture, which is upside down to OpenGL
    bool in_front = false;
    for (const size_t i : draw_order(scene)) {
        const Draw& draw = scene.draws[i];
        if (draw.front && !in_front) {
            gl.glDepthMask(GL_TRUE);
            gl.glClear(GL_DEPTH_BUFFER_BIT);
        }
        in_front = in_front || draw.front;
        if (!drawable(draw)) continue;
        set_state(draw);
        bind(draw.texture, kPictureUnit);
        bind(draw.glow_texture, kGlowUnit);
        gl.glBindBufferRange(GL_UNIFORM_BUFFER, kParamsBlock, params.id(), static_cast<GLintptr>(params_at + i * step),
                             sizeof(CardDraw));
        gl.glDrawElementsBaseVertex(
            GL_TRIANGLES, static_cast<GLsizei>(draw.index_count / 3 * 3), GL_UNSIGNED_SHORT,
            offset(order_at + order.offset_of(draw.indices)),
            static_cast<GLint>((corners_at + corners.offset_of(draw.vertices)) / sizeof(Vertex)));
    }
}

// The flat layer: no light, no depth, alpha blended.
void GlRenderer::Device::draw_overlay(const Scene& scene) const {
    programs.flat.use();
    no_array.bind();
    gl.glDisable(GL_DEPTH_TEST);
    gl.glDisable(GL_CULL_FACE);
    gl.glEnable(GL_BLEND);
    gl.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const Quad& quad : scene.overlay) {
        CardQuad p{};
        if (!place(quad, {frame.width(), frame.height()}, texture(quad.texture) != nullptr, p)) continue;
        bind(quad.texture, kPictureUnit);
        gl.glUniform4fv(programs.quad, sizeof(p) / sizeof(p.edges), p.edges);
        gl.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
}

GlRenderer::GlRenderer(std::unique_ptr<Device> device) : device_(std::move(device)) {}

GlRenderer::~GlRenderer() {
    device_->window.make_current();
}

std::unique_ptr<GlRenderer> GlRenderer::create(Window& window, std::string& why, Driver driver) {
    why = window.missing_opengl();
    if (!why.empty()) return nullptr;
    try {
        window.sdl().make_current();
        const std::string card = card_name(Api());
        if (driver == Driver::CardOnly && draws_on_the_processor(card)) {
            why = "no graphics card, only " + card;
            return nullptr;
        }
        return std::unique_ptr<GlRenderer>(new GlRenderer(std::make_unique<Device>(window.sdl())));
    } catch (const std::exception& error) {
        why = error.what();
        return nullptr;
    }
}

bool GlRenderer::draw(const Scene& scene, int width, int height, Image* picture) {
    Device& d = *device_;
    if (width <= 0 || height <= 0 || width > d.most || height > d.most) return false;
    d.window.make_current();
    d.frame.resize(width, height);
    d.frame.bind();
    d.update_textures(scene);
    d.clear(scene);
    d.draw_world(scene);
    d.draw_overlay(scene);
    if (picture) {
        *picture = {width, height, d.frame.read()};
        if (d.gl.glGetError() != GL_NO_ERROR) return false;
    }
    d.frame.show(d.window);
    if (d.window.background()) d.gl.glFlush();  // unseen nothing is shown, which would send the frame to the card
    return true;
}

void GlRenderer::forget_textures() {
    device_->window.make_current();
    device_->textures.clear();
}

}  // namespace fl
