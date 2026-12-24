// Motions of characters (.anm): for each joint how it is turned over time (docs/formate.md).
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/channel.h"
#include "assets/figure.h"
#include "assets/utf.h"
#include "core/math.h"

namespace fl {

// Adds the motions of one file whose names (lower case) are wanted and not yet there.
void add_motions(const Utf& utf, const std::set<std::string>& wanted, std::map<std::string, Motion>& motions);

// A motion that has begun, `at` seconds into it.
struct Layer {
    const Motion* motion = nullptr;
    double at = 0;
    float share = 1;  // how far it has taken over from the layers before it
};

// Bone space to model space for every bone. Body, hands and face have their own motions at the same time: for each
// bone the last layer that names it wins, or is mixed with those before it. Without layers this is the bind pose.
// `walks`: somebody else moves the figure along with the root of its motion (root_at), only its height is left here.
std::vector<Mat4> pose(const Figure& figure, const std::vector<Layer>& layers, bool walks = false);

// Turns joints after the motions: a head looks at something, a hand reaches for it.
struct Aim {
    std::string bone;                  // lower case, the end of the chain
    int above = 0;                     // how many joints over it turn along
    Vec3 target;                       // in the space of the figure
    Vec3 front{0, 0, 1}, up{0, 1, 0};  // axes of the end bone: the one that faces the target, the one that stays up
    Vec3 upward{0, 1, 0};              // where `up` is to point, in the space of the figure
    bool reach = false;                // the end goes to the target instead of only facing it
    bool free = false;                 // the limits of the joints do not hold
    float share = 1;                   // how far it has taken over from the motion
};

// false if the figure has no such bone, then nothing changes.
bool aim(const Figure& figure, std::vector<Mat4>& pose, const Aim& aim);

// How far the root of a motion has gone and turned over the floor since its start. false if it does not name the root.
bool root_at(const Motion& motion, double at, Mat4& out);

}  // namespace fl
