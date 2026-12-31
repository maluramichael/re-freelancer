#include "game/particles.h"

#include <algorithm>
#include <cmath>

#include "render/visibility.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180;
constexpr std::uint32_t kOne = 2, kSourceColor = 3, kInvSourceColor = 4, kSourceAlpha = 5, kDestColor = 9;
constexpr size_t kMaxBoards = 16383;  // four vertices each, counted in 16 bits
constexpr size_t kMaxBeamPoints = 256;
constexpr float kBlurStretch = 0.03f;  // metres of tail per m/s, chosen by eye in Librelancer

constexpr std::uint32_t kTexName = ale_id("BasicApp_TexName");
constexpr std::uint32_t kColor = ale_id("BasicApp_Color");
constexpr std::uint32_t kAlpha = ale_id("BasicApp_Alpha");
constexpr std::uint32_t kSize = ale_id("BasicApp_Size");
constexpr std::uint32_t kRotate = ale_id("BasicApp_Rotate");
constexpr std::uint32_t kTexFrame = ale_id("BasicApp_TexFrame");
constexpr std::uint32_t kCommonTexFrame = ale_id("BasicApp_CommonTexFrame");
constexpr std::uint32_t kUseCommonTexFrame = ale_id("BasicApp_UseCommonTexFrame");
constexpr std::uint32_t kFlipU = ale_id("BasicApp_FlipTexU");
constexpr std::uint32_t kFlipV = ale_id("BasicApp_FlipTexV");
constexpr std::uint32_t kMotionBlur = ale_id("BasicApp_MotionBlur");
constexpr std::uint32_t kScale = ale_id("RectApp_Scale");
constexpr std::uint32_t kLength = ale_id("RectApp_Length");
constexpr std::uint32_t kWidth = ale_id("RectApp_Width");
constexpr std::uint32_t kCenterOnPos = ale_id("RectApp_CenterOnPos");

std::uint32_t packed(Vec3 color, float alpha) {
    const auto byte = [](float value) {
        return static_cast<std::uint32_t>(std::lround(std::min(1.0f, std::max(0.0f, value)) * 255));
    };
    return byte(alpha) << 24 | byte(color.x) << 16 | byte(color.y) << 8 | byte(color.z);
}

bool adds(const EffectNode& node) {
    return node.blend_target == kOne || node.blend_target == kInvSourceColor;
}

Blend particle_blend(const EffectNode& node) {
    if (node.blend_source == kDestColor && node.blend_target == kSourceColor) return Blend::ModulateTwice;
    return adds(node) ? Blend::Add : Blend::Alpha;
}

// Keyed sizes interpolate between their keys, both over particle age and over sparam.
float max_size(const EffectNode& node, std::uint32_t id) {
    const auto found = node.floats.find(id);
    if (found == node.floats.end()) return 0;
    float most = 0;
    for (const auto& set : found->second.sets)
        for (const auto& key : set.keys) {
            if (!std::isfinite(key.value)) return Bounds3::kInfinity;
            most = std::max(most, std::fabs(key.value));
        }
    return most;
}

}  // namespace

float ParticleSystem::appearance_extent(const EffectNode& node) {
    if (node.kind == "FLBeamAppearance") return 0.5f * max_size(node, kWidth);
    if (node.kind == "FxRectAppearance") {
        const float length = max_size(node, kLength), width = max_size(node, kWidth);
        // A rectangle can shift by half its length before placing its corners.
        return (2 * length + width) * max_size(node, kScale);
    }
    return 3 * max_size(node, kSize);
}

bool ParticleSystem::motion_blurred(const EffectNode& node) {
    return node.kind == "FxBasicAppearance" && node.number(kMotionBlur, 0) != 0;
}

void ParticleSystem::include_particles(Bounds3& bounds) const {
    for (const Appearance& appearance : appearances_) {
        if (appearance.child) {
            for (const Particle& particle : appearance.particles)
                if (particle.plays) particle.plays->include_particles(bounds);
            continue;
        }
        const Mat4& world = parts_[appearance.part].world;
        for (const Particle& particle : appearance.particles) {
            const float tail =
                appearance.blurred ? kBlurStretch * length(transform_direction(world, particle.velocity)) : 0;
            bounds.include(transform_point(world, particle.position), appearance.extent + tail);
        }
    }
}

struct ParticleSystem::Batch {
    Scene& scene;
    SpriteBook& sprites;
    Appearance& appearance;
    const EffectNode& node;
    std::vector<const Image*> images;  // one per billboard

    // Corners as the index list expects them: upper left, upper right, lower left, lower right.
    void add(const Vertex (&corners)[4], const Image* image) {
        if (image && adds(node) && node.blend_source == kSourceAlpha) image = sprites.weighted(*image);
        images.push_back(image);
        appearance.vertices.insert(appearance.vertices.end(), corners, corners + 4);
    }
};

std::uint32_t ParticleSystem::color_of(const EffectNode& node, float share, Blend blend) const {
    const auto colors = node.colors.find(kColor);
    const Vec3 color = colors == node.colors.end() ? Vec3{1, 1, 1} : colors->second.value(sparam_, share);
    const auto alphas = node.floats.find(kAlpha);
    const float alpha = alphas == node.floats.end() ? 1 : alphas->second.value(sparam_, share);
    // Adding ignores alpha, so a source weighted by alpha has to carry it in the colour.
    const bool weighted = blend == Blend::Add && node.blend_source == kSourceAlpha;
    return packed(weighted ? color * std::min(1.0f, std::max(0.0f, alpha)) : color, alpha);
}

ParticleSystem::Board ParticleSystem::board(const Appearance& appearance, const Particle& particle,
                                            const Camera& camera) const {
    const Part& part = parts_[appearance.part];
    const EffectNode& node = *part.node;
    const float share = share_of(particle);
    const Vec3 moving = normalize(transform_direction(part.world, particle.velocity));
    Board result;
    result.center = transform_point(part.world, particle.position);
    Vec3 right = camera.right, up = camera.up;
    float half_x = node.keyed(kSize, sparam_, share), half_y = half_x, angle = 0;
    if (node.kind == "FxRectAppearance") {
        // Lies along its flight and turns about it towards the camera.
        const float scale = node.keyed(kScale, sparam_, share);
        half_x = node.keyed(kLength, sparam_, share) * scale;
        half_y = node.keyed(kWidth, sparam_, share) * scale;
        if (length(moving) > 0) right = moving;
        up = normalize(cross(camera.eye - result.center, right));
        if (node.number(kCenterOnPos, 0) == 0) result.center = result.center + right * half_x;
    } else {
        angle = node.keyed(kRotate, sparam_, share) * kDegrees;
        const Vec3 flat = cross(moving * -1, {0, 1, 0});
        if (node.kind == "FxPerpAppearance" && length(flat) > 0) {
            // Stands across its flight.
            right = normalize(flat);
            up = normalize(cross(right, moving * -1));
            half_x = half_y = half_x * 0.5f;
        }
    }
    const float sine = std::sin(angle), cosine = std::cos(angle);
    result.across = (right * sine + up * cosine) * half_y;
    result.along = (right * cosine - up * sine) * half_x;
    result.color = color_of(node, share, particle_blend(node));
    if (appearance.blurred) blur(result, transform_direction(part.world, particle.velocity), camera);
    return result;
}

void ParticleSystem::blur(Board& board, Vec3 velocity, const Camera& camera) {
    const Vec3 to_camera = normalize(camera.eye - board.center);
    const Vec3 sideways = cross(normalize(velocity), to_camera);
    const float seen = length(sideways);  // 0 for a flight straight at the camera
    if (seen <= 0) return;
    const Vec3 right = sideways * (1 / seen), up = cross(to_camera, right);
    const float half = length(board.across), tail = length(velocity) * kBlurStretch * seen;
    board.across = right * half;
    board.along = up * (half + tail * 0.5f);
    board.center = board.center - up * (tail * 0.5f);
}

namespace {

// The part of the texture a particle shows.
SpriteCell cell_of(const EffectNode& node, const SpriteBook& sprites, float sparam, float frame) {
    SpriteCell cell = sprites.cell(node.text(kTexName), node.number(kUseCommonTexFrame, 0) != 0
                                                            ? node.curve(kCommonTexFrame, sparam, frame)
                                                            : node.keyed(kTexFrame, sparam, frame));
    // A texture no library has shows nothing, instead of a plain square.
    static const Image nothing = [] {
        Image image;
        image.width = image.height = 1;
        image.pixels = {0};
        return image;
    }();
    if (!cell.image && !node.text(kTexName).empty()) cell.image = &nothing;
    if (node.number(kFlipU, 0) != 0) std::swap(cell.left, cell.right);
    if (node.number(kFlipV, 0) != 0) std::swap(cell.top, cell.bottom);
    return cell;
}

}  // namespace

void ParticleSystem::add_boards(Batch& batch, const Camera& camera) const {
    const std::vector<Particle>& particles = batch.appearance.particles;
    std::vector<std::pair<float, size_t>> order;  // distance from the camera, particle
    const Mat4& world = parts_[batch.appearance.part].world;
    for (size_t i = 0; i < particles.size() && i < kMaxBoards; ++i)
        order.push_back({length(transform_point(world, particles[i].position) - camera.eye), i});
    // Mixing needs the far ones first; adding does not care.
    if (!adds(batch.node))
        std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const bool common = batch.node.number(kUseCommonTexFrame, 0) != 0;
    for (const auto& entry : order) {
        const Particle& particle = particles[entry.second];
        const Board shape = board(batch.appearance, particle, camera);
        const SpriteCell cell =
            cell_of(batch.node, batch.sprites, sparam_, common ? static_cast<float>(time_) : share_of(particle));
        const auto corner = [&](float x, float y, float u, float v) {
            const Vec3 at = shape.center + shape.across * x + shape.along * y;
            return Vertex{at, {0, 1, 0}, shape.color, u, v};
        };
        const Vertex corners[4] = {corner(-1, 1, cell.left, cell.top), corner(1, 1, cell.right, cell.top),
                                   corner(-1, -1, cell.left, cell.bottom), corner(1, -1, cell.right, cell.bottom)};
        batch.add(corners, cell.image);
    }
}

void ParticleSystem::add_beam(Batch& batch, const Camera& camera) const {
    const std::vector<Particle>& particles = batch.appearance.particles;
    const size_t count = std::min(particles.size(), kMaxBeamPoints);
    if (count < 2) return;
    const Mat4& world = parts_[batch.appearance.part].world;
    const bool common = batch.node.number(kUseCommonTexFrame, 0) != 0;
    const SpriteCell cell =
        cell_of(batch.node, batch.sprites, sparam_, common ? static_cast<float>(time_) : share_of(particles[0]));
    const Blend blend = particle_blend(batch.node);
    // Two ribbons crossed along the particles.
    for (int ribbon = 0; ribbon < 2; ++ribbon) {
        Vec3 forward, at[2], side[2];
        std::uint32_t color[2] = {};
        for (size_t i = 0; i < count; ++i) {
            at[1] = transform_point(world, particles[i].position);
            if (i + 1 < count) forward = normalize(transform_point(world, particles[i + 1].position) - at[1]);
            Vec3 across = normalize(cross(normalize(camera.eye - at[1]), forward));
            if (ribbon == 1) across = cross(across, forward);
            const float share = share_of(particles[i]);
            side[1] = across * (batch.node.keyed(kWidth, sparam_, share) * 0.5f);
            color[1] = color_of(batch.node, share, blend);
            if (i > 0 && batch.images.size() < kMaxBoards) {
                const float near_v = (i - 1) % 2 ? cell.top : cell.bottom;
                const float far_v = i % 2 ? cell.top : cell.bottom;
                const Vertex corners[4] = {{at[0] + side[0], {0, 1, 0}, color[0], cell.left, near_v},
                                           {at[0] - side[0], {0, 1, 0}, color[0], cell.right, near_v},
                                           {at[1] + side[1], {0, 1, 0}, color[1], cell.left, far_v},
                                           {at[1] - side[1], {0, 1, 0}, color[1], cell.right, far_v}};
                batch.add(corners, cell.image);
            }
            at[0] = at[1];
            side[0] = side[1];
            color[0] = color[1];
        }
    }
}

// One draw per run of billboards with the same picture.
void ParticleSystem::add_draws(const Batch& batch) {
    const size_t count = std::min(batch.images.size(), kMaxBoards);
    for (size_t first = 0, end = 0; first < count; first = end) {
        for (end = first + 1; end < count && batch.images[end] == batch.images[first];) ++end;
        Draw draw;
        draw.vertices = batch.appearance.vertices.data() + first * 4;
        draw.vertex_count = (end - first) * 4;
        draw.indices = indices_.data();
        draw.index_count = (end - first) * 6;
        draw.texture = batch.images[first];
        draw.two_sided = draw.backdrop = true;
        draw.blend = particle_blend(batch.node);
        batch.scene.draws.push_back(draw);
    }
}

void ParticleSystem::draw(Scene& scene, SpriteBook& sprites) {
    if (scene.culls()) {
        Bounds3 bounds;
        include_particles(bounds);
        if (!in_view(scene, bounds)) return;
    }
    const Mat4& view = scene.view;
    Camera camera;
    camera.eye = transform_point(inverse_rigid(view), {});
    camera.right = {view.m[0][0], view.m[0][1], view.m[0][2]};
    camera.up = {view.m[1][0], view.m[1][1], view.m[1][2]};
    // The index list must not move once a draw points into it, so it gets its full size first. A beam has two ribbons.
    size_t most = 0;
    for (const Appearance& appearance : appearances_)
        most = std::max(most, std::min(appearance.particles.size() * 2, kMaxBoards));
    for (size_t quad = indices_.size() / 6; quad < most; ++quad)
        for (const int corner : {0, 2, 1, 1, 2, 3}) indices_.push_back(static_cast<std::uint16_t>(quad * 4 + corner));
    for (Appearance& appearance : appearances_) {
        if (appearance.child) {
            for (const Particle& particle : appearance.particles)
                if (particle.plays) particle.plays->draw(scene, sprites);
            continue;
        }
        appearance.vertices.clear();
        Batch batch{scene, sprites, appearance, *parts_[appearance.part].node, {}};
        if (batch.node.kind == "FLBeamAppearance")
            add_beam(batch, camera);
        else
            add_boards(batch, camera);
        add_draws(batch);
    }
}

}  // namespace fl
