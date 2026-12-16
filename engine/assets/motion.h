// Motions of characters (.anm): for each joint how it is turned over time (docs/formate.md).
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/figure.h"
#include "assets/utf.h"
#include "core/math.h"

namespace fl {

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};

Mat4 to_matrix(Quat turn);

struct Key {
    double time = 0;  // seconds
    Vec3 shift;       // added to the origin of the joint
    Quat turn;        // the whole turn against the parent bone
};

struct Motion {
    float root_height = 0;                          // of the hips above the floor
    std::map<std::string, std::vector<Key>> bones;  // by the lower-case name of the bone; the root's turns the figure
};

// Adds the motions of one file whose names (lower case) are wanted and not yet there.
void add_motions(const Utf& utf, const std::set<std::string>& wanted, std::map<std::string, Motion>& motions);

// A motion that has begun, `at` seconds into it.
struct Layer {
    const Motion* motion = nullptr;
    double at = 0;
};

// Bone space to model space for every bone. Body, hands and face have their own motions at the same time: for each
// bone the last layer that names it wins. Without layers this is the bind pose.
std::vector<Mat4> pose(const Figure& figure, const std::vector<Layer>& layers);

}  // namespace fl
