// Structure and joint records taken from Librelancer (MIT, Utf/Cmp/CmpFile.cs, ModelFile.cs, Utf/*Construct.cs).
// A joint record is two 64-byte names (parent, child), the origin, for the moving kinds an offset, a 3x3 rotation in
// rows and the limits of the movement.
#include "assets/model.h"
#include "core/text.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace fl {
namespace {

struct JointKind {
    const char* name;
    size_t record_size;
    bool has_offset;
};

constexpr JointKind kJoints[] = {
    {"Fix", 176, false}, {"Loose", 176, false}, {"Rev", 208, true}, {"Pris", 208, true}, {"Sphere", 212, true},
};

struct Joint {
    std::string parent;
    std::string child;
    Mat4 local;
};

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

Joint read_joint(ByteView record, bool has_offset) {
    Joint joint;
    joint.parent = lower(fixed_name(record.slice(0, 64)));
    joint.child = lower(fixed_name(record.slice(64, 64)));
    const Vec3 origin = read_vec3(record, 128);
    const Vec3 offset = has_offset ? read_vec3(record, 140) : Vec3{};
    const size_t rotation = has_offset ? 152 : 140;
    Mat4 turn;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            turn.m[row][column] = record.read<float>(rotation + static_cast<size_t>(row * 3 + column) * 4);
    joint.local = translation(origin) * turn * translation(offset * -1.0f);
    return joint;
}

// Joints by the lower-case name of the part they carry.
std::map<std::string, Joint> read_joints(const UtfNode& compound) {
    std::map<std::string, Joint> joints;
    const UtfNode* cons = compound.child("Cons");
    if (!cons) return joints;
    for (const JointKind& kind : kJoints) {
        const UtfNode* block = cons->child(kind.name);
        if (!block) continue;
        for (size_t at = 0; at + kind.record_size <= block->data.size; at += kind.record_size) {
            const Joint joint = read_joint(block->data.slice(at, kind.record_size), kind.has_offset);
            joints[joint.child] = joint;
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
            model.hardpoints.push_back(
                {entry.name, part * translation(read_vec3(position->data, 0)) * turn, kind[0] == 'R'});
        }
    }
}

// Every triangle of the reference must exist, so that drawing needs no further checks.
void validate(const Model& model, const MeshRef& ref) {
    const auto found = model.meshes.find(ref.mesh);
    if (found == model.meshes.end()) return;  // the mesh comes from another file
    const VMesh& mesh = found->second;
    if (size_t{ref.first_group} + ref.group_count > mesh.groups.size())
        throw std::runtime_error("model part refers to missing mesh groups");
    for (size_t g = ref.first_group; g < size_t{ref.first_group} + ref.group_count; ++g) {
        const MeshGroup& group = mesh.groups[g];
        const size_t base = size_t{ref.start_vertex} + group.start_vertex;
        for (size_t i = group.first_index; i < size_t{group.first_index} + group.index_count; ++i)
            if (base + mesh.indices[i] >= mesh.vertices.size())
                throw std::runtime_error("model part refers to missing vertices");
    }
}

// Model space transform of a part: its own joint, then the joints of all its parents.
Mat4 resolve(const std::map<std::string, Joint>& joints, const std::string& name) {
    Mat4 transform;
    std::string current = lower(name);
    for (size_t depth = 0; depth <= joints.size(); ++depth) {
        const auto joint = joints.find(current);
        if (joint == joints.end()) return transform;
        transform = joint->second.local * transform;
        current = joint->second.parent;
    }
    throw std::runtime_error("model joints form a loop");
}

void add_compound(const UtfNode& root, const UtfNode& compound, Model& model) {
    const std::map<std::string, Joint> joints = read_joints(compound);
    for (const UtfNode& entry : compound.children) {
        const std::string object = text_of(entry, "Object name");
        const UtfNode* file = root.child(text_of(entry, "File name"));
        if (object.empty() || !file) continue;  // the joint list, or a camera
        add_meshes(*file, model);
        model.parts.push_back({object, resolve(joints, object), read_levels(*file)});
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
    } else {
        model.parts.push_back({"Root", Mat4{}, read_levels(root)});
        add_hardpoints(root, Mat4{}, model);
    }
    for (const ModelPart& part : model.parts)
        for (const MeshRef& ref : part.levels) validate(model, ref);
    return model;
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
