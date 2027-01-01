// A skinned character of the game (.dfm): bones, the finest mesh with the weights of its points, hardpoints
// (docs/formate.md).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "assets/mesh.h"
#include "assets/utf.h"
#include "core/math.h"

namespace fl {

struct Bone {
    std::string name;  // lower case
    int parent = -1;
    Vec3 origin;  // of its joint, in the space of the parent bone
    Mat4 rest;    // the turn of the joint itself; what a motion says is added to it
    Mat4 bind;    // bone space to model space, as the mesh was made
    // How far a ball joint turns from its rest around x, y and z, radians. Both zero: the file names no limits.
    Vec3 least, most;
};

struct Weight {
    int bone = 0;
    float share = 1;
};

struct FigureGroup {
    std::uint32_t material = 0;  // name_crc
    VertexRange vertices;
    std::vector<std::uint16_t> indices;
};

struct FigureHardpoint {
    std::string name;  // lower case
    int bone = 0;
    Mat4 local;             // to bone space
    bool external = false;  // the matching hardpoint of another part can drive this bone
};

struct Figure {
    std::vector<Bone> bones;
    std::vector<int> order;                  // the bones, every parent before its children
    std::vector<Vertex> vertices;            // as the mesh was made
    std::vector<std::pair<int, int>> spans;  // of each vertex: first and number of its weights
    std::vector<Weight> weights;
    std::vector<FigureGroup> groups;
    std::vector<FigureHardpoint> hardpoints;
};

// Throws std::runtime_error on damaged data.
Figure load_figure(const Utf& utf);

// The vertices moved along with the bones; `pose` holds bone space to model space for every bone.
void skin(const Figure& figure, const std::vector<Mat4>& pose, std::vector<Vertex>& out);

// The pose the mesh was made in.
std::vector<Mat4> bind_pose(const Figure& figure);

// Where a hardpoint is in that pose. false if the figure has no hardpoint of that name.
bool hardpoint_at(const Figure& figure, const std::vector<Mat4>& pose, const std::string& name, Mat4& out);

}  // namespace fl
