// The particles of one effect: emitters fill appearances, fields push the particles, and every appearance becomes
// billboards of a Scene. The rules follow Librelancer (MIT, src/LibreLancer/Fx) where it has them; the code is our own
// and the choices it leaves open are listed in docs/formate.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/effect.h"
#include "assets/material.h"
#include "data/arsenal.h"
#include "render/scene.h"

namespace fl {

// A picture of a texture and the part of it to use.
struct SpriteCell {
    const Image* image = nullptr;  // nullptr: unknown name
    float left = 0, top = 0, right = 1, bottom = 1;
};

// The textures the effects draw with, by name.
class SpriteBook {
public:
    void add(const Utf& library);  // a .txm file; the first definition of a name wins
    // Names this book does not have are looked up there; `other` must outlive this.
    void share(SpriteBook* other) { shared_ = other; }
    // `share` (0..1) picks the frame of an animated texture.
    SpriteCell cell(const std::string& name, float share) const;
    // The same picture with its colour already multiplied by its alpha: the renderers add without looking at alpha.
    const Image* weighted(const Image& image);

private:
    MaterialLibrary library_;
    std::map<std::string, FrameAnimation> animations_;
    std::map<const Image*, Image> weighted_;
    SpriteBook* shared_ = nullptr;
};

class ParticleSystem;

struct Particle {
    Vec3 position, velocity;  // in the space of its appearance
    double age = 0, life = 0;
    size_t emitter = 0;
    std::shared_ptr<ParticleSystem> plays;  // of a FxParticleAppearance: the effect where the particle is
};

class ParticleSystem {
public:
    // Keeps pointers into `file`. The same seed gives the same particles. `depth`: 1 for the effect a particle plays.
    ParticleSystem(const EffectFile& file, const EffectDef& effect, std::uint32_t seed, int depth = 0);

    // One step of `dt` seconds with the effect attached at `at`. `sparam` is what the game feeds in, 0..1.
    void update(double dt, const Mat4& at, float sparam);
    // Appends the billboards, facing the camera of `scene`, after what is already there: they test the depth but leave
    // none. The draws point into this object and into `sprites` and last until the next call.
    void draw(Scene& scene, SpriteBook& sprites);

    // Off: nothing new comes, what flies lives out its time.
    void set_emitting(bool on) { emitting_ = on; }

    size_t count() const;   // particles alive
    bool finished() const;  // nothing left and nothing more to come

private:
    struct Part {
        const EffectNode* node = nullptr;  // nullptr for the root
        int parent = -1;                   // earlier in parts_
        bool root = false;                 // takes the place the effect is attached at
        Mat4 world;
    };
    struct Emitter {
        size_t part = 0, appearance = 0;
        double owed = 0;  // particles due, with their fraction
        size_t alive = 0;
        bool started = false;
    };
    struct Appearance {
        size_t part = 0;
        std::vector<size_t> fields;  // parts
        std::vector<Particle> particles;
        std::vector<Vertex> vertices;      // four per billboard, of the last draw
        const EffectDef* child = nullptr;  // FxParticleAppearance: draws no billboards, its particles play this
        float extent = 0;  // maximum distance from a particle to a billboard or beam corner, before motion blur
        bool blurred = false;
    };
    struct Camera {
        Vec3 eye, right, up;
    };
    // A rectangle in the world: `across` to the right edge of the texture, `along` to its upper edge.
    struct Board {
        Vec3 center, across, along;
        std::uint32_t color = 0;
    };
    // What the billboards of one appearance have in common while they are built.
    struct Batch;

    static float appearance_extent(const EffectNode& node);
    static bool motion_blurred(const EffectNode& node);
    void include_particles(Bounds3& bounds) const;
    void build_parts(const EffectFile& file, const EffectDef& effect);
    // The part that is about to be placed, if it shows something: billboards or a sub-effect.
    void add_appearance(const EffectFile& file, const EffectNode& node);
    void play_children(Appearance& appearance, double dt, float sparam);
    // Makes the emitters and gives the appearances their fields; `placed` says where each part index went.
    void connect(const EffectDef& effect, const std::map<std::uint32_t, size_t>& placed);
    size_t appearance_of(size_t part) const;  // appearances_.size() if the part is none
    void move_parts(const Mat4& at);
    // How the fields of an appearance change the velocity of a particle in a step.
    struct Push {
        Vec3 pull;       // per second
        Vec3 wind;       // the velocity the air drags a particle to
        float drag = 0;  // how fast, per second
    };
    Push push_of(const Appearance& appearance) const;
    void age(Appearance& appearance, float dt);
    void emit(Emitter& emitter, double dt);
    void spawn(Emitter& emitter, double age);
    float random(float from, float to);
    static float share_of(const Particle& particle);  // of its life, 0..1
    Board board(const Appearance& appearance, const Particle& particle, const Camera& camera) const;
    std::uint32_t color_of(const EffectNode& node, float share, Blend blend) const;
    // Turns the billboard into its flight as far as the screen shows it, and draws it a tail.
    static void blur(Board& board, Vec3 velocity, const Camera& camera);
    void add_boards(Batch& batch, const Camera& camera) const;
    void add_beam(Batch& batch, const Camera& camera) const;
    void add_draws(const Batch& batch);

    std::vector<Part> parts_;  // parents before children
    std::vector<Emitter> emitters_;
    std::vector<Appearance> appearances_;
    std::vector<std::uint16_t> indices_;  // two triangles per four vertices, shared by all draws
    double time_ = 0;
    float sparam_ = 1;
    const EffectFile* file_;
    int depth_;
    bool emitting_ = true;
    std::uint32_t state_;  // of the random numbers
};

// An effect ready to play: its file and its textures. It must outlive its particle systems.
struct EffectAsset {
    EffectFile file;
    SpriteBook sprites;
    const EffectDef* effect = nullptr;  // in `file`
    EffectType type;
    std::string sound;  // snd_effect of its [Effect], "" for none
};

// The effect behind an [Effect] name; nullptr if that has no particles or their file is missing.
// `shapes`: a book with the textures any effect may use, which must outlive the effect; without it they are loaded for
// this effect alone.
std::unique_ptr<EffectAsset> load_effect(const EffectCatalogue& catalogue, const std::string& name,
                                         SpriteBook* shapes = nullptr);

}  // namespace fl
