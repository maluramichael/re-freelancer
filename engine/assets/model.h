// A .cmp (several parts joined together) or .3db (one part) model, in its resting pose, and how its parts move
// (docs/formate.md).
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/channel.h"
#include "assets/mesh.h"
#include "assets/utf.h"
#include "core/bounds.h"

namespace fl {

// What carries a part: its parent and how it may move against it.
struct ModelJoint {
    enum class Kind { Fixed, Turn, Slide, Ball };
    std::string parent;  // lower case
    Vec3 origin;         // in the parent's space
    Mat4 turn;           // the part around its origin, at rest
    Kind kind = Kind::Fixed;
    Vec3 axis;                // of Turn and Slide, in the parent's space
    float low = 0, high = 0;  // their limits: radians, metres
};

struct ModelPart {
    std::string name;
    Mat4 transform;               // part space to model space, at rest
    std::vector<MeshRef> levels;  // levels of detail, the finest first; empty for parts without a surface
    // Per level the depth up to which it is drawn, in metres at the game's own field of view. Beyond the last one the
    // part is not drawn. Empty: always the finest.
    std::vector<float> reach;
};

// A named place on a model where something is mounted or happens: guns, engines, docking points.
struct Hardpoint {
    std::string name;
    Mat4 transform;           // to model space
    bool turns = false;       // a "Revolute" hardpoint, for example a turret mount
    float low = 0, high = 0;  // how far that one turns around its y axis, radians
};

struct Model {
    std::map<std::uint32_t, VMesh> meshes;  // by name_crc
    std::vector<ModelPart> parts;
    std::vector<Hardpoint> hardpoints;
    std::map<std::string, ModelJoint> joints;  // by the lower-case name of the part they carry
    std::map<std::string, Motion> motions;     // by lower-case name: "sc_open dock1", "sc_fire" ...
    Sphere rest_bounds;                        // encloses every level in the resting pose
};

// What moves a model right now.
struct ModelPose {
    struct Running {
        const Motion* motion = nullptr;
        double at = 0;  // seconds into it
    };
    std::vector<Running> motions;         // a part that several move follows the last one
    std::map<std::string, float> angles;  // joints set by hand, such as a turret's; lower case
    std::set<std::string> broken;         // parts that are gone, with all they carry; lower case

    bool rests() const { return motions.empty() && angles.empty(); }
};

// Throws std::runtime_error on damaged data, or if a part refers to triangles outside its mesh.
Model load_model(const Utf& utf);

// Is the part gone, or one that carries it?
bool broken_off(const Model& model, const std::string& part, const ModelPose& pose);

// The game's distances are meant for a camera that sees 70 degrees across a 4:3 picture: the tangent of half of that
// width and of half the height.
constexpr float kLodWidth = 0.700208f;
constexpr float kLodHeight = kLodWidth * 3 / 4;

// The "LODranges" the game data gives for a model, by lower-case part name; "" holds those of every other part.
using LodRanges = std::map<std::string, std::vector<float>>;

// Puts them over the model's own switch distances.
void set_lod_ranges(Model& model, const LodRanges& ranges);

// Which level of a part is drawn at this depth, -1 for none.
int level_at(const ModelPart& part, float depth);

// Part space to model space for every part of the model, in the order of the parts.
std::vector<Mat4> pose_parts(const Model& model, const ModelPose& pose);

// Sphere around the finest level of all parts, in model space.
void model_bounds(const Model& model, Vec3& center, float& radius);

}  // namespace fl
