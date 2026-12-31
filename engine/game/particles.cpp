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
constexpr size_t kMaxAlive = 500;    // per emitter, if it names no limit
constexpr float kMostAtOnce = 4000;  // particles of one emitter in a step
constexpr size_t kMaxChildren = 32;  // per appearance

constexpr std::uint32_t kNodeLifeSpan = ale_id("Node_LifeSpan");
constexpr std::uint32_t kInitialParticles = ale_id("Emitter_InitialParticles");
constexpr std::uint32_t kFrequency = ale_id("Emitter_Frequency");
constexpr std::uint32_t kInitLifeSpan = ale_id("Emitter_InitLifeSpan");
constexpr std::uint32_t kPressure = ale_id("Emitter_Pressure");
constexpr std::uint32_t kMaxParticles = ale_id("Emitter_MaxParticles");
constexpr std::uint32_t kGravity = ale_id("GravityField_Gravity");
constexpr std::uint32_t kAirSpeed = ale_id("AirField_Magnitude");
constexpr std::uint32_t kAirApproach = ale_id("AirField_Approach");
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
    if (is_billboard(node.kind))
        appearances_.push_back({parts_.size(), {}, {}, {}, nullptr, appearance_extent(node), motion_blurred(node)});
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
