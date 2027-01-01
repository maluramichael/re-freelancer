// Field names and the joint records as in Librelancer (MIT, Utf/Dfm, Utf/*Construct.cs). "Bone to root" takes a
// point of the model into the space of the bone, and a joint's origin lies in the space of its parent bone; both are
// checked against the data (the bind pose puts every joint where the parent says).
#include "assets/figure.h"

#include <algorithm>
#include <map>
#include <stdexcept>

#include "assets/model.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr int kMostBones = 1024;

const UtfNode& need(const UtfNode& node, const char* path) {
    const UtfNode* found = node.find(path);
    if (!found) throw std::runtime_error("figure without " + std::string(path));
    return *found;
}

std::string text_of(const UtfNode& node) {
    size_t length = 0;
    while (length < node.data.size && node.data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(node.data.data), length);
}

template <class T>
std::vector<T> array_of(const UtfNode& node, const char* name) {
    const ByteView data = need(node, name).data;
    std::vector<T> values(data.size / sizeof(T));
    for (size_t i = 0; i < values.size(); ++i) values[i] = data.read<T>(i * sizeof(T));
    return values;
}

std::vector<Vec3> vectors_of(const UtfNode& node, const char* name) {
    const std::vector<float> flat = array_of<float>(node, name);
    std::vector<Vec3> values(flat.size() / 3);
    for (size_t i = 0; i < values.size(); ++i) values[i] = {flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]};
    return values;
}

// 9 floats in rows, from `offset`.
Mat4 turn_at(ByteView data, size_t offset) {
    Mat4 turn;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            turn.m[row][column] = data.read<float>(offset + static_cast<size_t>(row * 3 + column) * 4);
    return turn;
}

// Bone space to model space; the file holds the way into the bone.
Mat4 bone_matrix(const UtfNode& leaf) {
    const ByteView matrix = leaf.data;
    return inverse_rigid(translation({matrix.read<float>(36), matrix.read<float>(40), matrix.read<float>(44)}) *
                         turn_at(matrix, 0));
}

void add_hardpoints(const UtfNode& file, int bone, Figure& figure) {
    const UtfNode* folder = file.child("Hardpoints");
    if (!folder) return;
    for (const UtfNode& kind : folder->children)
        for (const UtfNode& entry : kind.children) {
            const UtfNode* position = entry.child("Position");
            const UtfNode* orientation = entry.child("Orientation");
            if (!position || !orientation) continue;
            const Vec3 at{position->data.read<float>(0), position->data.read<float>(4), position->data.read<float>(8)};
            figure.hardpoints.push_back({lower(entry.name), bone, translation(at) * turn_at(orientation->data, 0)});
        }
}

int read_bone(const UtfNode& root, const UtfNode& part, Figure& figure) {
    const std::string name = lower(text_of(need(part, "Object name")));
    const int index = need(part, "Index").data.read<std::int32_t>(0);
    const UtfNode& file = need(root, text_of(need(part, "File name")).c_str());
    if (index < 0 || index > kMostBones) throw std::runtime_error("bone index out of range");
    // the numbers have gaps: an unused slot stays an unnamed bone without a parent
    if (index >= static_cast<int>(figure.bones.size())) figure.bones.resize(static_cast<size_t>(index) + 1);
    figure.bones[static_cast<size_t>(index)].name = name;
    figure.bones[static_cast<size_t>(index)].bind = bone_matrix(need(file, "Bone to root"));
    add_hardpoints(file, index, figure);
    return index;
}

int bone_named(const Figure& figure, ByteView field) {
    size_t length = 0;
    while (length < field.size && field.data[length]) ++length;
    const std::string name = lower(std::string(reinterpret_cast<const char*>(field.data), length));
    for (size_t i = 0; i < figure.bones.size(); ++i)
        if (figure.bones[i].name == name) return static_cast<int>(i);
    throw std::runtime_error("joint of an unknown bone: " + name);
}

bool has_bone_order(const std::vector<const UtfNode*>& files, const std::map<std::string, int>& listed) {
    if (files.size() > static_cast<size_t>(kMostBones) + 1) return false;
    for (size_t i = 0; i < files.size(); ++i) {
        const auto found = listed.find(lower(files[i]->name));
        if (found != listed.end() && found->second != static_cast<int>(i)) return false;
    }
    return true;
}

// The bone files also include bones driven by other parts. Their file order gives the slots omitted from Cmpnd.
void add_loose_hardpoints(const UtfNode& root, const std::map<std::string, int>& listed, Figure& figure) {
    const auto root_bone = std::find_if(figure.bones.begin(), figure.bones.end(),
                                        [](const Bone& bone) { return !bone.name.empty() && bone.parent < 0; });
    if (root_bone == figure.bones.end()) return;
    const int top = static_cast<int>(root_bone - figure.bones.begin());
    const Mat4 from_model = inverse_rigid(root_bone->bind);
    std::vector<const UtfNode*> files;
    for (const UtfNode& file : root.children)
        if (file.child("Bone to root")) files.push_back(&file);
    const bool ordered = has_bone_order(files, listed);
    for (size_t i = 0; i < files.size(); ++i) {
        const UtfNode& file = *files[i];
        if (listed.count(lower(file.name)) || !file.child("Hardpoints")) continue;
        const Mat4 bind = bone_matrix(need(file, "Bone to root"));
        if (ordered) {
            if (i >= figure.bones.size()) figure.bones.resize(i + 1);
            Bone& bone = figure.bones[i];
            bone.parent = top;
            bone.bind = bind;
            bone.rest = from_model * bind;
        }
        const size_t before = figure.hardpoints.size();
        add_hardpoints(file, ordered ? static_cast<int>(i) : top, figure);
        for (size_t j = before; j < figure.hardpoints.size(); ++j) {
            FigureHardpoint& point = figure.hardpoints[j];
            point.external = ordered;
            if (!ordered) point.local = from_model * bind * point.local;
        }
    }
}

// Who hangs on whom: two 64-byte names, the origin and the turn at rest.
void read_joints(const UtfNode& compound, Figure& figure) {
    static constexpr struct {
        const char* name;
        size_t size;
        size_t rest;  // where the turn of the joint is
    } kKinds[] = {{"Fix", 176, 140}, {"Loose", 176, 140}, {"Rev", 208, 152}, {"Pris", 208, 152}, {"Sphere", 212, 152}};
    const UtfNode& cons = need(compound, "Cons");
    for (const auto& kind : kKinds) {
        const UtfNode* block = cons.child(kind.name);
        if (!block) continue;
        for (size_t at = 0; at + kind.size <= block->data.size; at += kind.size) {
            const ByteView record = block->data.sub(at, kind.size);
            Bone& child = figure.bones[static_cast<size_t>(bone_named(figure, record.sub(64, 64)))];
            child.parent = bone_named(figure, record.sub(0, 64));
            child.origin = {record.read<float>(128), record.read<float>(132), record.read<float>(136)};
            child.rest = turn_at(record, kind.rest);
            if (kind.size != 212) continue;  // a ball joint: lower and upper end of each axis follow the turn
            const auto limit = [&](size_t i) { return record.read<float>(kind.rest + 36 + 4 * i); };
            child.least = {limit(0), limit(2), limit(4)};
            child.most = {limit(1), limit(3), limit(5)};
        }
    }
}

void sort_bones(Figure& figure) {
    std::vector<bool> placed(figure.bones.size());
    for (size_t round = 0; figure.order.size() < figure.bones.size(); ++round) {
        if (round > figure.bones.size()) throw std::runtime_error("figure joints form a loop");
        for (size_t i = 0; i < figure.bones.size(); ++i) {
            const int parent = figure.bones[i].parent;
            if (placed[i] || (parent >= 0 && !placed[static_cast<size_t>(parent)])) continue;
            placed[i] = true;
            figure.order.push_back(static_cast<int>(i));
        }
    }
}

// The strips of one material as single triangles, all wound the same way.
FigureGroup read_group(const UtfNode& node) {
    FigureGroup group;
    group.material = name_crc(text_of(need(node, "Material_name")));
    const std::vector<std::uint16_t> strip = array_of<std::uint16_t>(node, "Tristrip_indices");
    for (size_t i = 0; i + 2 < strip.size(); ++i) {
        const std::uint16_t a = strip[i], b = strip[i + 1], c = strip[i + 2];
        if (a == b || b == c || a == c) continue;
        group.indices.insert(group.indices.end(), {a, i % 2 ? c : b, i % 2 ? b : c});
    }
    group.vertices = rebase_indices(group.indices.data(), group.indices.size());
    return group;
}

// A vertex is one corner: a point with its texture place.
void read_mesh(const UtfNode& mesh, Figure& figure) {
    const UtfNode& geometry = need(mesh, "Geometry");
    const auto corners = array_of<std::int32_t>(geometry, "Point_indices");
    const auto places = array_of<std::int32_t>(geometry, "UV0_indices");
    const auto uv = array_of<float>(geometry, "UV0");
    const auto first = array_of<std::int32_t>(geometry, "Point_bone_first");
    const auto count = array_of<std::int32_t>(geometry, "Point_bone_count");
    const auto ids = array_of<std::int32_t>(geometry, "Bone_id_chain");
    const auto shares = array_of<float>(geometry, "Bone_weight_chain");
    const std::vector<Vec3> points = vectors_of(geometry, "Points");
    const std::vector<Vec3> normals = vectors_of(geometry, "Vertex_normals");
    for (size_t i = 0; i < std::min(ids.size(), shares.size()); ++i) {
        if (ids[i] < 0 || ids[i] >= static_cast<int>(figure.bones.size())) throw std::runtime_error("unknown bone");
        figure.weights.push_back({ids[i], shares[i]});
    }
    for (size_t i = 0; i < corners.size(); ++i) {
        const auto point = static_cast<size_t>(corners[i]);
        const auto place = static_cast<size_t>(places.at(i));
        Vertex vertex;
        vertex.position = points.at(point);
        vertex.normal = normals.at(point);
        vertex.u = uv.at(place * 2);
        vertex.v = uv.at(place * 2 + 1);
        figure.vertices.push_back(vertex);
        const int from = first.at(point), size = count.at(point);
        if (from < 0 || size < 0 || static_cast<size_t>(from) + static_cast<size_t>(size) > figure.weights.size())
            throw std::runtime_error("point weights outside the chain");
        figure.spans.emplace_back(from, size);
    }
    const UtfNode& groups = need(mesh, "Face_groups");
    for (const UtfNode& node : groups.children) {
        if (!node.is_folder) continue;
        figure.groups.push_back(read_group(node));
        const VertexRange range = figure.groups.back().vertices;
        if (size_t{range.first} + range.count > figure.vertices.size())
            throw std::runtime_error("triangle outside the mesh");
    }
}

}  // namespace

Figure load_figure(const Utf& utf) {
    Figure figure;
    const UtfNode& root = utf.root();
    const UtfNode& compound = need(root, "Cmpnd");
    std::vector<const UtfNode*> parts;
    for (const UtfNode& entry : compound.children)
        if (entry.child("Object name") && entry.child("Index")) parts.push_back(&entry);
    std::map<std::string, int> listed;
    for (const UtfNode* part : parts) {
        const int index = read_bone(root, *part, figure);
        listed.emplace(lower(text_of(need(*part, "File name"))), index);
    }
    read_joints(compound, figure);
    add_loose_hardpoints(root, listed, figure);
    sort_bones(figure);
    if (figure.order.empty()) throw std::runtime_error("figure without bones");
    read_mesh(need(root, "MultiLevel/Mesh0"), figure);
    return figure;
}

std::vector<Mat4> bind_pose(const Figure& figure) {
    std::vector<Mat4> pose;
    pose.reserve(figure.bones.size());
    for (const Bone& bone : figure.bones) pose.push_back(bone.bind);
    return pose;
}

void skin(const Figure& figure, const std::vector<Mat4>& pose, std::vector<Vertex>& out) {
    // From the mesh as made to the mesh as posed, per bone.
    std::vector<Mat4> moves;
    moves.reserve(figure.bones.size());
    for (size_t i = 0; i < figure.bones.size(); ++i) moves.push_back(pose[i] * inverse_rigid(figure.bones[i].bind));
    out = figure.vertices;
    for (size_t i = 0; i < out.size(); ++i) {
        const Vertex& made = figure.vertices[i];
        Vec3 position, normal;
        float total = 0;
        for (int w = figure.spans[i].first; w < figure.spans[i].first + figure.spans[i].second; ++w) {
            const Weight& weight = figure.weights[static_cast<size_t>(w)];
            const Mat4& move = moves[static_cast<size_t>(weight.bone)];
            position = position + transform_point(move, made.position) * weight.share;
            normal = normal + transform_direction(move, made.normal) * weight.share;
            total += weight.share;
        }
        if (total <= 0) continue;
        out[i].position = position * (1.0f / total);
        out[i].normal = normalize(normal);
    }
}

bool hardpoint_at(const Figure& figure, const std::vector<Mat4>& pose, const std::string& name, Mat4& out) {
    for (const FigureHardpoint& point : figure.hardpoints) {
        if (!same_name(point.name, name)) continue;
        out = pose[static_cast<size_t>(point.bone)] * point.local;
        return true;
    }
    return false;
}

}  // namespace fl
