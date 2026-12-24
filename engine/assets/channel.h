// How the joints of a figure or a model move over time: the scripts below "Animation" in .anm and .cmp files
// (docs/formate.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "assets/utf.h"
#include "core/math.h"

namespace fl {

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};

Mat4 to_matrix(Quat q);
// The turn of a matrix that has no scale.
Quat to_quaternion(const Mat4& turn);
// `t` (0..1) of the way from one turn to the other, the shorter way round.
Quat slerp(Quat a, Quat b, float t);

struct Key {
    double time = 0;  // seconds
    float angle = 0;  // of a joint with one axis: radians around it, or metres along it
    Vec3 shift;       // added to the origin of the joint
    Quat turn;        // of a bone the whole turn against its parent, of a model part the turn from its rest
};

struct Motion {
    float root_height = 0;                          // of the hips above the floor
    std::map<std::string, std::vector<Key>> bones;  // by the lower-case name of the bone; the root's turns the figure
    double length = 0;                              // seconds until the last key
};

Motion read_motion(const UtfNode& script);

// Between two keys, the shorter way round. `around`: the angle is a turn, so that a jump from half a turn to minus half
// a turn is no way at all.
Key sample(const std::vector<Key>& keys, double at, bool around = false);

}  // namespace fl
