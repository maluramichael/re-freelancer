// Structure and joint records taken from Librelancer (MIT, Utf/Cmp/CmpFile.cs, ModelFile.cs, Utf/*Construct.cs).
// A joint record is two 64-byte names (parent, child), the origin, for the moving kinds an offset, a 3x3 rotation in
// rows and the limits of the movement.
#include "assets/model.h"
#include "core/text.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

namespace fl {
namespace {

using Kind = ModelJoint::Kind;

struct JointKind {
    const char* name;
    size_t record_size;
    bool has_offset;
    Kind kind;
};

constexpr JointKind kJoints[] = {
    {"Fix", 176, false, Kind::Fixed}, {"Loose", 176, false, Kind::Ball}, {"Rev", 208, true, Kind::Turn},
    {"Pris", 208, true, Kind::Slide}, {"Sphere", 212, true, Kind::Ball},
};

using Joints = std::map<std::string, ModelJoint>;

Vec3 read_vec3(ByteView data, size_t offset) {
    return {data.read<float>(offset), data.read<float>(offset + 4), data.read<float>(offset + 8)};
}

std::string text_of(const UtfNode& node, const char* child) {
    const UtfNode* leaf = node.child(child);
    if (!leaf) return "";
    size_t length = 0;
    while (length < leaf->data.size && leaf->data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(leaf->data.data), length);
}

std::string fixed_name(ByteView field) {
    size_t length = 0;
    while (length < field.size && field.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(field.data), length);
}

ModelJoint read_joint(ByteView record, const JointKind& kind) {
    ModelJoint joint;
    joint.kind = kind.kind;
    joint.parent = lower(fixed_name(record.sub(0, 64)));
    joint.origin = read_vec3(record, 128);
    const Vec3 offset = kind.has_offset ? read_vec3(record, 140) : Vec3{};
    const size_t rotation = kind.has_offset ? 152 : 140;
    Mat4 turn;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            turn.m[row][column] = record.read<float>(rotation + static_cast<size_t>(row * 3 + column) * 4);
    joint.turn = turn * translation(offset * -1.0f);
    if (kind.kind == Kind::Turn || kind.kind == Kind::Slide) {
        joint.axis = read_vec3(record, 188);
        joint.low = record.read<float>(200);
        joint.high = record.read<float>(204);
    }
    return joint;
}

Joints read_joints(const UtfNode& compound) {
    Joints joints;
    const UtfNode* cons = compound.child("Cons");
    if (!cons) return joints;
    for (const JointKind& kind : kJoints) {
        const UtfNode* block = cons->child(kind.name);
        if (!block) continue;
        for (size_t at = 0; at + kind.record_size <= block->data.size; at += kind.record_size) {
            const ByteView record = block->data.sub(at, kind.record_size);
            joints[lower(fixed_name(record.sub(64, 64)))] = read_joint(record, kind);
        }
    }
    return joints;
}

void add_meshes(const UtfNode& node, Model& model) {
    const UtfNode* library = node.child("VMeshLibrary");
    if (!library) return;
    for (const UtfNode& entry : library->children)
        if (const UtfNode* data = entry.child("VMeshData"))
            model.meshes.emplace(name_crc(entry.name), parse_vmesh(data->data));
}

// MultiLevel/Switch2 of a part holds where each level starts and ends, in depth times the tangent of half the width of
// the view.
std::vector<float> read_reach(const UtfNode& node, size_t levels) {
    std::vector<float> reach;
    const UtfNode* switches = node.find("MultiLevel/Switch2");
    if (!switches) return reach;
    for (size_t i = 1; i <= levels && (i + 1) * 4 <= switches->data.size; ++i)
        reach.push_back(switches->data.read<float>(i * 4) / kLodWidth);
    return reach;
}

std::vector<MeshRef> read_levels(const UtfNode& node) {
    std::vector<MeshRef> levels;
    if (const UtfNode* multi = node.child("MultiLevel")) {
        for (int i = 0;; ++i) {
            const UtfNode* ref = multi->find("Level" + std::to_string(i) + "/VMeshPart/VMeshRef");
            if (!ref) break;
            levels.push_back(parse_mesh_ref(ref->data));
        }
    } else if (const UtfNode* ref = node.find("VMeshPart/VMeshRef")) {
        levels.push_back(parse_mesh_ref(ref->data));
    }
    return levels;
}

// Hardpoints/Fixed and /Revolute of one part: a position and a 3x3 orientation in rows, relative to the part.
void add_hardpoints(const UtfNode& file, const Mat4& part, Model& model) {
    const UtfNode* folder = file.child("Hardpoints");
    if (!folder) return;
    for (const char* kind : {"Fixed", "Revolute"}) {
        const UtfNode* group = folder->child(kind);
        if (!group) continue;
        for (const UtfNode& entry : group->children) {
            const UtfNode* position = entry.child("Position");
            const UtfNode* orientation = entry.child("Orientation");
            if (!position || !orientation) continue;
            Mat4 turn;
            for (int row = 0; row < 3; ++row)
                for (int column = 0; column < 3; ++column)
                    turn.m[row][column] = orientation->data.read<float>(static_cast<size_t>(row * 3 + column) * 4);
            Hardpoint point{entry.name, part * translation(read_vec3(position->data, 0)) * turn, kind[0] == 'R'};
            const UtfNode *low = entry.child("Min"), *high = entry.child("Max");
            if (point.turns && low && high && low->data.size >= 4 && high->data.size >= 4) {
                point.low = std::min(low->data.read<float>(0), high->data.read<float>(0));
                point.high = std::max(low->data.read<float>(0), high->data.read<float>(0));
            }
            model.hardpoints.push_back(std::move(point));
        }
    }
}

// Every triangle of the reference must exist, so that drawing needs no further checks.
void validate(const Model& model, MeshRef& ref) {
    const auto found = model.meshes.find(ref.mesh);
    if (found == model.meshes.end()) return;  // the mesh comes from another file
    const VMesh& mesh = found->second;
    if (size_t{ref.first_group} + ref.group_count > mesh.groups.size())
        throw std::runtime_error("model part refers to missing mesh groups");
    float radius_squared = 0;
    for (size_t g = ref.first_group; g < size_t{ref.first_group} + ref.group_count; ++g) {
        const MeshGroup& group = mesh.groups[g];
        const size_t base = size_t{ref.start_vertex} + group.vertices.first;
        for (size_t i = group.first_index; i < size_t{group.first_index} + group.index_count; ++i) {
            const size_t vertex = base + mesh.indices[i];
            if (vertex >= mesh.vertices.size()) throw std::runtime_error("model part refers to missing vertices");
            const Vec3 offset = mesh.vertices[vertex].position - ref.center;
            const float distance_squared = dot(offset, offset);
            radius_squared =
                std::isfinite(distance_squared) ? std::max(radius_squared, distance_squared) : Bounds3::kInfinity;
        }
    }
    if (std::isfinite(radius_squared)) ref.cull_radius = std::max(std::sqrt(radius_squared), ref.radius);
}

Sphere rest_bounds(const Model& model) {
    Bounds3 bounds;
    for (const ModelPart& part : model.parts) {
        const float scale = stretch(part.transform);
        for (const MeshRef& ref : part.levels) {
            if (ref.cull_radius < 0 || !std::isfinite(scale)) return {};
            bounds.include(transform_point(part.transform, ref.center), ref.cull_radius * scale);
        }
    }
    if (bounds.empty()) return {};
    const Vec3 half = (bounds.high - bounds.low) * 0.5f;
    return {bounds.low + half, length(half)};
}

// A joint with one axis that has moved by `value`. The axis lies in the space of the parent: only so do the wheels and
// fans of the sets turn around their own middle.
Mat4 moved(const ModelJoint& joint, float value) {
    if (joint.kind == Kind::Slide) return translation(joint.origin + joint.axis * value) * joint.turn;
    if (joint.kind != Kind::Turn) return translation(joint.origin) * joint.turn;
    const Vec3 axis = joint.axis * std::sin(value / 2);
    return translation(joint.origin) * from_quaternion(std::cos(value / 2), axis.x, axis.y, axis.z) * joint.turn;
}

Mat4 local_of(const ModelJoint& joint, const std::string& name, const ModelPose& pose) {
    const auto angle = pose.angles.find(name);
    if (angle != pose.angles.end()) return moved(joint, angle->second);
    for (auto running = pose.motions.rbegin(); running != pose.motions.rend(); ++running) {
        const auto keys = running->motion->bones.find(name);
        if (keys == running->motion->bones.end()) continue;
        const Key key = sample(keys->second, running->at, joint.kind == Kind::Turn);
        if (joint.kind == Kind::Ball) return translation(joint.origin + key.shift) * to_matrix(key.turn) * joint.turn;
        return moved(joint, key.angle);
    }
    return translation(joint.origin) * joint.turn;
}

// Model space transform of a part: its own joint, then the joints of all its parents.
Mat4 resolve(const Joints& joints, const std::string& name, const ModelPose& pose) {
    Mat4 transform;
    std::string current = lower(name);
    for (size_t depth = 0; depth <= joints.size(); ++depth) {
        const auto joint = joints.find(current);
        if (joint == joints.end()) return transform;
        transform = local_of(joint->second, current, pose) * transform;
        current = joint->second.parent;
    }
    throw std::runtime_error("model joints form a loop");
}

void add_motions(const UtfNode& root, Model& model) {
    const UtfNode* scripts = root.find("Animation/Script");
    if (!scripts) return;
    for (const UtfNode& script : scripts->children) {
        Motion motion = read_motion(script);
        if (!motion.bones.empty()) model.motions[lower(script.name)] = std::move(motion);
    }
}

void add_compound(const UtfNode& root, const UtfNode& compound, Model& model) {
    model.joints = read_joints(compound);
    for (const UtfNode& entry : compound.children) {
        const std::string object = text_of(entry, "Object name");
        const UtfNode* file = root.child(text_of(entry, "File name"));
        if (object.empty() || !file) continue;  // the joint list, or a camera
        add_meshes(*file, model);
        std::vector<MeshRef> levels = read_levels(*file);
        std::vector<float> reach = read_reach(*file, levels.size());
        model.parts.push_back({object, resolve(model.joints, object, {}), std::move(levels), std::move(reach)});
        add_hardpoints(*file, model.parts.back().transform, model);
    }
}

}  // namespace

Model load_model(const Utf& utf) {
    Model model;
    const UtfNode& root = utf.root();
    add_meshes(root, model);
    if (const UtfNode* compound = root.child("Cmpnd")) {
        add_compound(root, *compound, model);
        add_motions(root, model);
    } else {
        std::vector<MeshRef> levels = read_levels(root);
        std::vector<float> reach = read_reach(root, levels.size());
        model.parts.push_back({"Root", Mat4{}, std::move(levels), std::move(reach)});
        add_hardpoints(root, Mat4{}, model);
    }
    for (ModelPart& part : model.parts)
        for (MeshRef& ref : part.levels) validate(model, ref);
    if (model.parts.size() > 1) model.rest_bounds = rest_bounds(model);
    return model;
}

void set_lod_ranges(Model& model, const LodRanges& ranges) {
    for (ModelPart& part : model.parts) {
        auto found = ranges.find(lower(part.name));
        if (found == ranges.end()) found = ranges.find("");
        if (found == ranges.end()) continue;
        // As many levels as the data names; the levels after them keep the model's own.
        for (size_t i = 0; i < part.levels.size() && i + 1 < found->second.size(); ++i) {
            if (i < part.reach.size())
                part.reach[i] = found->second[i + 1];
            else
                part.reach.push_back(found->second[i + 1]);
        }
    }
}

int level_at(const ModelPart& part, float depth) {
    if (part.reach.empty()) return 0;
    for (size_t i = 0; i < part.reach.size(); ++i)
        if (depth <= part.reach[i]) return static_cast<int>(i);
    return -1;
}

bool broken_off(const Model& model, const std::string& part, const ModelPose& pose) {
    if (pose.broken.empty()) return false;
    std::string current = lower(part);
    for (size_t depth = 0; depth <= model.joints.size(); ++depth) {
        if (pose.broken.count(current)) return true;
        const auto joint = model.joints.find(current);
        if (joint == model.joints.end()) return false;
        current = joint->second.parent;
    }
    return false;
}

std::vector<Mat4> pose_parts(const Model& model, const ModelPose& pose) {
    std::vector<Mat4> placed;
    placed.reserve(model.parts.size());
    for (const ModelPart& part : model.parts)
        placed.push_back(pose.rests() ? part.transform : resolve(model.joints, part.name, pose));
    return placed;
}

void model_bounds(const Model& model, Vec3& center, float& radius) {
    Vec3 low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
    for (const ModelPart& part : model.parts) {
        if (part.levels.empty()) continue;
        const Vec3 c = transform_point(part.transform, part.levels[0].center);
        const float r = part.levels[0].radius;
        low = {std::min(low.x, c.x - r), std::min(low.y, c.y - r), std::min(low.z, c.z - r)};
        high = {std::max(high.x, c.x + r), std::max(high.y, c.y + r), std::max(high.z, c.z + r)};
    }
    if (low.x > high.x) {
        center = {};
        radius = 1;
        return;
    }
    center = (low + high) * 0.5f;
    radius = 0;
    for (const ModelPart& part : model.parts)
        if (!part.levels.empty())
            radius = std::max(radius, length(transform_point(part.transform, part.levels[0].center) - center) +
                                          part.levels[0].radius);
}

}  // namespace fl
