// The rules follow Librelancer (MIT, src/LibreLancer/Fx: ParticleEffectInstance, the emitters, the appearances and its
// particle shaders); the code is our own. What it does not settle is marked "assumed" here and in docs/formate.md.
#include "game/particles.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDegrees = kPi / 180;
constexpr std::uint32_t kOne = 2, kSourceColor = 3, kInvSourceColor = 4, kSourceAlpha = 5, kDestColor = 9;
constexpr size_t kMaxAlive = 500;     // per emitter, if it names no limit
constexpr float kMostAtOnce = 4000;   // particles of one emitter in a step
constexpr size_t kMaxBoards = 16383;  // four vertices each, counted in 16 bits
constexpr size_t kMaxBeamPoints = 256;
constexpr size_t kMaxChildren = 32;    // per appearance
constexpr float kBlurStretch = 0.03f;  // metres of tail per m/s, chosen by eye in Librelancer

constexpr std::uint32_t kNodeLifeSpan = ale_id("Node_LifeSpan");
constexpr std::uint32_t kInitialParticles = ale_id("Emitter_InitialParticles");
constexpr std::uint32_t kFrequency = ale_id("Emitter_Frequency");
constexpr std::uint32_t kInitLifeSpan = ale_id("Emitter_InitLifeSpan");
constexpr std::uint32_t kPressure = ale_id("Emitter_Pressure");
constexpr std::uint32_t kMaxParticles = ale_id("Emitter_MaxParticles");
constexpr std::uint32_t kGravity = ale_id("GravityField_Gravity");
constexpr std::uint32_t kAirSpeed = ale_id("AirField_Magnitude");
constexpr std::uint32_t kAirApproach = ale_id("AirField_Approach");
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
constexpr std::uint32_t kLifeName = ale_id("ParticleApp_LifeName");

bool ends_with(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// Meshes are not drawn.
bool is_billboard(const std::string& kind) {
    return ends_with(kind, "Appearance") && kind != "FxParticleAppearance" && kind != "FxMeshAppearance";
}

// Undoes turn, stretch and shift.
Mat4 inverse_affine(const Mat4& t) {
    const Vec3 x{t.m[0][0], t.m[1][0], t.m[2][0]}, y{t.m[0][1], t.m[1][1], t.m[2][1]};
    const Vec3 z{t.m[0][2], t.m[1][2], t.m[2][2]}, shift{t.m[0][3], t.m[1][3], t.m[2][3]};
    const float volume = dot(x, cross(y, z));
    Mat4 result;
    if (volume == 0) return result;
    const Vec3 rows[3] = {cross(y, z) * (1 / volume), cross(z, x) * (1 / volume), cross(x, y) * (1 / volume)};
    for (int i = 0; i < 3; ++i) {
        result.m[i][0] = rows[i].x;
        result.m[i][1] = rows[i].y;
        result.m[i][2] = rows[i].z;
        result.m[i][3] = -dot(rows[i], shift);
    }
    return result;
}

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

}  // namespace

void SpriteBook::add(const Utf& library) {
    library_.add(library);
    for (auto& animation : parse_frame_animations(library)) animations_.insert(std::move(animation));
}

SpriteCell SpriteBook::cell(const std::string& name, float share) const {
    const auto found = animations_.find(lower(name));
    if (found == animations_.end() || found->second.frames.empty()) {
        const Image* image = library_.texture(name);
        // Assumed: a name with a file ending means the texture of the plain name.
        if (!image) image = library_.texture(name.substr(0, name.rfind('.')));
        return image || !shared_ ? SpriteCell{image} : shared_->cell(name, share);
    }
    const std::vector<FrameRect>& frames = found->second.frames;
    const float clamped = std::min(1.0f, std::max(0.0f, share));
    const FrameRect& rect = frames[static_cast<size_t>(static_cast<float>(frames.size() - 1) * clamped)];
    const Image* image = library_.texture(name + "_" + std::to_string(rect.texture));
    return {image, rect.left, rect.top, rect.right, rect.bottom};
}

const Image* SpriteBook::weighted(const Image& image) {
    if (shared_) return shared_->weighted(image);
    const auto found = weighted_.find(&image);
    if (found != weighted_.end()) return &found->second;
    Image copy = image;
    for (std::uint32_t& pixel : copy.pixels) {
        const std::uint32_t alpha = pixel >> 24;
        std::uint32_t result = pixel & 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) result |= (((pixel >> shift) & 255u) * alpha + 127) / 255 << shift;
        pixel = result;
    }
    return &weighted_.emplace(&image, std::move(copy)).first->second;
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

ParticleSystem::ParticleSystem(const EffectFile& file, const EffectDef& effect, std::uint32_t seed, int depth)
    : file_(&file), depth_(depth), state_(seed ? seed : 1) {
    build_parts(file, effect);
}

void ParticleSystem::build_parts(const EffectFile& file, const EffectDef& effect) {
    std::set<std::uint32_t> known;  // the part indices there are
    bool has_root = false;
    for (const EffectPart& part : effect.parts) {
        known.insert(part.index);
        has_root = has_root || part.flag == 1;
    }
    std::map<std::uint32_t, size_t> placed;  // part index -> place in parts_
    std::vector<bool> done(effect.parts.size());
    // Parents first. Parts that are each other's parent are never placed.
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < effect.parts.size(); ++i) {
            const EffectPart& source = effect.parts[i];
            const auto parent = placed.find(source.parent);
            if (done[i] || (parent == placed.end() && known.count(source.parent))) continue;
            Part part;
            part.node = file.node(source.node);
            if (parent != placed.end()) part.parent = static_cast<int>(parent->second);
            // Without a control root every top part hangs on the effect's place (assumed, as Librelancer does).
            part.root = part.parent < 0 && (source.flag == 1 || !has_root);
            placed[source.index] = parts_.size();
            if (part.node) add_appearance(file, *part.node);
            parts_.push_back(part);
            done[i] = more = true;
        }
    }
    connect(effect, placed);
}

// ponytail: one level of sub-effects (some name themselves), and only the effect played while the particle lives, not
// ParticleApp_DeathName.
void ParticleSystem::add_appearance(const EffectFile& file, const EffectNode& node) {
    if (is_billboard(node.kind)) appearances_.push_back({parts_.size()});
    if (node.kind != "FxParticleAppearance" || depth_ > 0) return;
    if (const EffectDef* child = file.effect(ale_id(node.text(kLifeName).c_str())))
        appearances_.push_back({parts_.size(), {}, {}, {}, child});
}

size_t ParticleSystem::appearance_of(size_t part) const {
    size_t index = 0;
    while (index < appearances_.size() && appearances_[index].part != part) ++index;
    return index;
}

void ParticleSystem::connect(const EffectDef& effect, const std::map<std::uint32_t, size_t>& placed) {
    for (const EffectPair& pair : effect.pairs) {
        const auto source = placed.find(pair.source), target = placed.find(pair.target);
        if (source == placed.end() || target == placed.end()) continue;
        const size_t from = source->second, to = target->second;
        if (!parts_[from].node || !parts_[to].node) continue;
        const size_t fed = appearance_of(to), pushed = appearance_of(from);
        if (ends_with(parts_[from].node->kind, "Emitter") && fed < appearances_.size())
            emitters_.push_back({from, fed});
        if (ends_with(parts_[to].node->kind, "Field") && pushed < appearances_.size())
            appearances_[pushed].fields.push_back(to);
    }
}

void ParticleSystem::move_parts(const Mat4& at) {
    const auto when = static_cast<float>(time_);
    for (Part& part : parts_) {
        // A part with neither parent nor root stays in the world: that is how trails are left behind.
        const Mat4 base = part.parent >= 0 ? parts_[static_cast<size_t>(part.parent)].world : part.root ? at : Mat4{};
        part.world = part.node ? base * part.node->transform.at(sparam_, when) : base;
    }
}

void ParticleSystem::update(double dt, const Mat4& at, float sparam) {
    time_ += dt;
    sparam_ = sparam;
    move_parts(at);
    for (Appearance& appearance : appearances_) age(appearance, static_cast<float>(dt));
    for (Emitter& emitter : emitters_) emit(emitter, dt);
    for (Appearance& appearance : appearances_)
        if (appearance.child) play_children(appearance, dt, sparam);
}

// Each particle carries its effect along, turned as the appearance is (assumed).
void ParticleSystem::play_children(Appearance& appearance, double dt, float sparam) {
    const Mat4& world = parts_[appearance.part].world;
    for (size_t i = 0; i < appearance.particles.size() && i < kMaxChildren; ++i) {
        Particle& particle = appearance.particles[i];
        if (!particle.plays)
            particle.plays = std::make_shared<ParticleSystem>(*file_, *appearance.child,
                                                              static_cast<std::uint32_t>(random(1, 1e6f)), depth_ + 1);
        Mat4 place = world;
        const Vec3 at = transform_point(world, particle.position);
        place.m[0][3] = at.x;
        place.m[1][3] = at.y;
        place.m[2][3] = at.z;
        particle.plays->update(dt, place, sparam);
    }
}

// ponytail: gravity and air push; radial, turbulence and collide fields are left out, as in Librelancer.
ParticleSystem::Push ParticleSystem::push_of(const Appearance& appearance) const {
    Push push;
    const auto when = static_cast<float>(time_);
    const Mat4 back = inverse_affine(parts_[appearance.part].world);
    for (const size_t index : appearance.fields) {
        const Part& field = parts_[index];
        const Vec3 up = transform_direction(back, normalize(transform_direction(field.world, {0, 1, 0})));
        if (field.node->kind == "FxGravityField")
            push.pull = push.pull - up * field.node->curve(kGravity, sparam_, when);
        if (field.node->kind == "FxAirField") {
            // Assumed: the air blows along the field's own +Y, the way an emitter does.
            push.wind = push.wind + up * field.node->curve(kAirSpeed, sparam_, when);
            push.drag = std::max(push.drag, field.node->curve(kAirApproach, sparam_, when));
        }
    }
    return push;
}

void ParticleSystem::age(Appearance& appearance, float dt) {
    const Push push = push_of(appearance);
    const float dragged = std::min(1.0f, push.drag * dt);
    auto& particles = appearance.particles;
    size_t kept = 0;
    for (Particle& particle : particles) {
        particle.age += dt;
        if (particle.age >= particle.life) {
            --emitters_[particle.emitter].alive;
            continue;
        }
        particle.velocity = particle.velocity + push.pull * dt + (push.wind - particle.velocity) * dragged;
        particle.position = particle.position + particle.velocity * dt;
        particles[kept++] = particle;
    }
    particles.resize(kept);
}

void ParticleSystem::emit(Emitter& emitter, double dt) {
    const EffectNode& node = *parts_[emitter.part].node;
    if (!emitting_) return;
    if (time_ > node.number(kNodeLifeSpan, std::numeric_limits<float>::infinity())) return;
    // Assumed: the initial particles come at once, on top of the steady flow.
    // max() first: it turns a NaN from a damaged file into 0, and nothing endless or below 0 stays in `owed`.
    if (!emitter.started) emitter.owed += std::min(kMostAtOnce, std::max(0.0f, node.number(kInitialParticles, 0)));
    emitter.started = true;
    const float frequency = node.curve(kFrequency, sparam_, static_cast<float>(time_));
    emitter.owed += std::min(dt, 3.0) * std::min(kMostAtOnce, std::max(0.0f, frequency));
    const float named = std::ceil(node.curve(kMaxParticles, sparam_, static_cast<float>(time_)));
    const size_t limit = named > 0 ? static_cast<size_t>(std::min(named, kMostAtOnce)) : kMaxAlive;
    const auto due = static_cast<size_t>(std::min(emitter.owed, static_cast<double>(kMostAtOnce)));
    emitter.owed -= std::floor(emitter.owed);
    const size_t count = std::min(due, limit > emitter.alive ? limit - emitter.alive : 0);
    // Spread over the step, the oldest first: a beam runs through its particles in this order.
    for (size_t i = 0; i < count; ++i)
        spawn(emitter, dt * static_cast<double>(count - 1 - i) / static_cast<double>(count));
}

float ParticleSystem::random(float from, float to) {
    // xorshift32
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return from + (to - from) * static_cast<float>(state_ >> 8) / 16777216.0f;
}

void ParticleSystem::spawn(Emitter& emitter, double age) {
    const Part& source = parts_[emitter.part];
    const EffectNode& node = *source.node;
    const auto when = static_cast<float>(time_);
    const auto value = [&](std::uint32_t id) { return node.curve(id, sparam_, when); };
    Particle particle;
    particle.age = age;
    particle.life = node.curve(kInitLifeSpan, sparam_, 0);
    particle.emitter = static_cast<size_t>(&emitter - emitters_.data());
    if (age >= particle.life) return;

    Vec3 position, direction{0, 1, 0};
    if (node.kind == "FxCubeEmitter") {
        const Vec3 half = Vec3{value(ale_id("CubeEmitter_Width")), value(ale_id("CubeEmitter_Height")),
                               value(ale_id("CubeEmitter_Depth"))} *
                          0.5f;
        position = {random(-half.x, half.x), random(-half.y, half.y), random(-half.z, half.z)};
    } else if (node.kind == "FxConeEmitter") {
        const float spread = random(value(ale_id("ConeEmitter_MinSpread")), value(ale_id("ConeEmitter_MaxSpread")));
        const Mat4 turned = rotation_y(random(-kPi, kPi)) * rotation_x(spread * kDegrees);
        direction = transform_direction(turned, direction);
        position = direction * random(value(ale_id("ConeEmitter_MinRadius")), value(ale_id("ConeEmitter_MaxRadius")));
    } else {
        const float height = random(-1, 1), around = random(-kPi, kPi);
        const float ring = std::sqrt(std::max(0.0f, 1 - height * height));
        direction = {ring * std::cos(around), height, ring * std::sin(around)};
        position =
            direction * random(value(ale_id("SphereEmitter_MinRadius")), value(ale_id("SphereEmitter_MaxRadius")));
    }
    Appearance& appearance = appearances_[emitter.appearance];
    const Mat4 into = inverse_affine(parts_[appearance.part].world) * source.world;
    particle.velocity = normalize(transform_direction(into, direction)) * value(kPressure);
    particle.position = transform_point(into, position) + particle.velocity * static_cast<float>(age);
    appearance.particles.push_back(particle);
    ++emitter.alive;
}

size_t ParticleSystem::count() const {
    size_t total = 0;
    for (const Appearance& appearance : appearances_) {
        total += appearance.particles.size();
        for (const Particle& particle : appearance.particles)
            if (particle.plays) total += particle.plays->count();
    }
    return total;
}

bool ParticleSystem::finished() const {
    for (const Emitter& emitter : emitters_) {
        const float end = parts_[emitter.part].node->number(kNodeLifeSpan, std::numeric_limits<float>::infinity());
        if (emitting_ && time_ <= end) return false;
    }
    return count() == 0;
}

float ParticleSystem::share_of(const Particle& particle) {
    return particle.life > 0 ? static_cast<float>(particle.age / particle.life) : 0;
}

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
    if (node.kind == "FxBasicAppearance" && node.number(kMotionBlur, 0) != 0)
        blur(result, transform_direction(part.world, particle.velocity), camera);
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

std::unique_ptr<EffectAsset> load_effect(const EffectCatalogue& catalogue, const std::string& name,
                                         SpriteBook* shapes) {
    const VisEffect* visual = catalogue.visual(name);
    if (!visual || visual->alchemy.empty()) return nullptr;
    auto asset = std::make_unique<EffectAsset>();
    asset->file = parse_effects(Utf::parse(read_file(visual->alchemy)));
    asset->effect = asset->file.effect(visual->crc);
    if (!asset->effect) return nullptr;
    if (const EffectType* type = catalogue.type(name)) asset->type = *type;
    asset->sound = catalogue.sound(name);
    for (const std::string& path : visual->textures) asset->sprites.add(Utf::parse(read_file(path)));
    asset->sprites.share(shapes);
    if (!shapes)
        for (const std::string& path : catalogue.shape_libraries) asset->sprites.add(Utf::parse(read_file(path)));
    return asset;
}

}  // namespace fl
