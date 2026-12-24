#include "assets/motion.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"

namespace fl {

void add_motions(const Utf& utf, const std::set<std::string>& wanted, std::map<std::string, Motion>& motions) {
    const UtfNode* scripts = utf.root().find("Animation/Script");
    if (!scripts) return;
    for (const UtfNode& script : scripts->children) {
        const std::string name = lower(script.name);
        if (wanted.count(name) && !motions.count(name)) motions[name] = read_motion(script);
    }
}

namespace {

// What the layers say about a bone, the later over the earlier ones. false if none names it.
bool key_of(const std::vector<Layer>& layers, const std::string& bone, Key& out) {
    std::vector<std::pair<const Layer*, const std::vector<Key>*>> found;
    for (auto layer = layers.rbegin(); layer != layers.rend(); ++layer) {
        const auto channel = layer->motion->bones.find(bone);
        if (channel == layer->motion->bones.end()) continue;
        found.emplace_back(&*layer, &channel->second);
        if (layer->share >= 1) break;
    }
    if (found.empty()) return false;
    out = sample(*found.back().second, found.back().first->at);
    for (size_t i = found.size() - 1; i-- > 0;) {
        Key next = sample(*found[i].second, found[i].first->at);
        out.time = 0;
        next.time = 1;
        out = sample({out, next}, found[i].first->share);
    }
    return true;
}

float height_of(const std::vector<Layer>& layers) {
    float height = 0;
    for (const Layer& layer : layers) {
        const float own = layer.motion->root_height;
        if (own > 0) height = height > 0 ? height + (own - height) * layer.share : own;
    }
    return height;
}

Mat4 turn_only(Mat4 m) {
    for (int i = 0; i < 3; ++i) m.m[i][3] = 0;
    return m;
}

Vec3 place_in(const Mat4& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

// `angle` within the two ends; a range written with its lower end above the upper one goes the long way round.
float held(float angle, float least, float most) {
    if (least <= most) return std::clamp(angle, least, most);
    if (angle >= least || angle <= most) return angle;
    return angle - most < least - angle ? most : least;
}

// The turn of a ball joint against its rest, held within what the joint names: about x, then y, then z.
Mat4 held_turn(const Mat4& turn, const Bone& bone) {
    const auto& m = turn.m;
    const float x = std::atan2(m[2][1], m[2][2]), y = std::asin(std::clamp(-m[2][0], -1.0f, 1.0f)),
                z = std::atan2(m[1][0], m[0][0]);
    return rotation_z(held(z, bone.least.z, bone.most.z)) * rotation_y(held(y, bone.least.y, bone.most.y)) *
           rotation_x(held(x, bone.least.x, bone.most.x));
}

bool limited(const Bone& bone) {
    return length(bone.least) > 0 || length(bone.most) > 0;
}

// The turn whose z axis is `front` and whose y axis is as near to `up` as that allows.
Mat4 facing(Vec3 front, Vec3 up) {
    const Vec3 ahead = normalize(front);
    Vec3 right = cross(up, ahead);
    if (length(right) < 1e-3f) right = cross(std::fabs(ahead.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, ahead);
    right = normalize(right);
    const Vec3 columns[3] = {right, cross(ahead, right), ahead};
    Mat4 turn;
    for (int i = 0; i < 3; ++i) {
        turn.m[0][i] = columns[i].x;
        turn.m[1][i] = columns[i].y;
        turn.m[2][i] = columns[i].z;
    }
    return turn;
}

Mat4 part_of(const Mat4& turn, float share) {
    return to_matrix(slerp({}, to_quaternion(turn), share));
}

// The joints of a pose, each against the one it hangs on.
class Skeleton {
public:
    Skeleton(const Figure& figure, std::vector<Mat4>& pose) : figure_(figure), pose_(pose), local_(pose.size()) {
        for (size_t i = 0; i < pose.size(); ++i) {
            const int parent = figure.bones[i].parent;
            local_[i] = parent < 0 ? pose[i] : inverse_rigid(pose[static_cast<size_t>(parent)]) * pose[i];
        }
    }
    const Mat4& local(int bone) const { return local_[static_cast<size_t>(bone)]; }
    Mat4 world(int bone) const { return pose_[static_cast<size_t>(bone)]; }

    void set_turn(int bone, const Mat4& turn) {
        Mat4& local = local_[static_cast<size_t>(bone)];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) local.m[i][j] = turn.m[i][j];
        for (const int index : figure_.order) {
            const int parent = figure_.bones[static_cast<size_t>(index)].parent;
            pose_[static_cast<size_t>(index)] =
                parent < 0 ? local_[static_cast<size_t>(index)]
                           : pose_[static_cast<size_t>(parent)] * local_[static_cast<size_t>(index)];
        }
    }

    // Turns the joint by `delta`, given in the space of the figure.
    void turn(int index, const Mat4& delta, bool free) {
        const Bone& bone = figure_.bones[static_cast<size_t>(index)];
        const Mat4 above = bone.parent < 0 ? Mat4() : turn_only(world(bone.parent));
        Mat4 own = inverse_rigid(above) * delta * turn_only(world(index));
        if (!free && limited(bone)) own = bone.rest * held_turn(inverse_rigid(bone.rest) * own, bone);
        set_turn(index, own);
    }

private:
    const Figure& figure_;
    std::vector<Mat4>& pose_;
    std::vector<Mat4> local_;
};

// Each joint above the end in turn brings the end nearer (cyclic coordinate descent). The chain starts at the end.
void reach_for(Skeleton& skeleton, const std::vector<int>& chain, const Aim& aim) {
    for (int round = 0; round < 12; ++round)
        for (size_t i = 1; i < chain.size(); ++i) {
            const Vec3 pivot = place_in(skeleton.world(chain[i]));
            const Vec3 from = place_in(skeleton.world(chain.front())) - pivot, to = aim.target - pivot;
            if (length(from) < 1e-4f || length(to) < 1e-4f) continue;
            const Vec3 a = normalize(from), b = normalize(to), axis = cross(a, b);
            if (length(axis) < 1e-6f) continue;
            const float half = std::acos(std::clamp(dot(a, b), -1.0f, 1.0f)) / 2;
            const Vec3 n = normalize(axis) * std::sin(half);
            skeleton.turn(chain[i], to_matrix({std::cos(half), n.x, n.y, n.z}), aim.free);
        }
}

// From the top of the chain down, each joint takes its share of what is still missing, the end all of it.
void face(Skeleton& skeleton, const std::vector<int>& chain, const Aim& aim) {
    const int end = chain.front();
    for (size_t i = chain.size(); i-- > 0;) {
        const Mat4 now = turn_only(skeleton.world(end));
        const Vec3 to = aim.target - place_in(skeleton.world(end));
        if (length(to) < 1e-4f) return;
        const Mat4 delta = facing(to, aim.upward) *
                           inverse_rigid(facing(transform_direction(now, aim.front), transform_direction(now, aim.up)));
        skeleton.turn(chain[i], part_of(delta, 1.0f / static_cast<float>(i + 1)), aim.free);
    }
}

}  // namespace

bool aim(const Figure& figure, std::vector<Mat4>& pose, const Aim& aim) {
    int end = -1;
    for (size_t i = 0; i < figure.bones.size(); ++i)
        if (figure.bones[i].name == aim.bone) end = static_cast<int>(i);
    if (end < 0) return false;
    std::vector<int> chain{end};  // from the end towards the root, which stays
    for (int i = 0; i < aim.above; ++i) {
        const int parent = figure.bones[static_cast<size_t>(chain.back())].parent;
        if (parent < 0 || figure.bones[static_cast<size_t>(parent)].parent < 0) break;
        chain.push_back(parent);
    }
    Skeleton skeleton(figure, pose);
    std::vector<Mat4> before;
    before.reserve(chain.size());
    for (const int bone : chain) before.push_back(turn_only(skeleton.local(bone)));

    if (aim.reach)
        reach_for(skeleton, chain, aim);
    else
        face(skeleton, chain, aim);
    if (aim.share < 1)
        for (size_t i = 0; i < chain.size(); ++i)
            skeleton.set_turn(
                chain[i], to_matrix(slerp(to_quaternion(before[i]), to_quaternion(turn_only(skeleton.local(chain[i]))),
                                          aim.share)));
    return true;
}

bool root_at(const Motion& motion, double at, Mat4& out) {
    const auto root = motion.bones.find("root");
    if (root == motion.bones.end()) return false;
    const Key key = sample(root->second, at);
    out = translation({key.shift.x, 0, key.shift.z}) * to_matrix(key.turn);
    return true;
}

std::vector<Mat4> pose(const Figure& figure, const std::vector<Layer>& layers, bool walks) {
    std::vector<Mat4> result = bind_pose(figure);
    if (layers.empty()) return result;
    const float height = height_of(layers);
    for (const int index : figure.order) {
        const Bone& bone = figure.bones[static_cast<size_t>(index)];
        Key key;
        const bool moved = key_of(layers, bone.name, key);
        if (bone.parent < 0) {
            result[static_cast<size_t>(index)] =
                walks ? translation({0, height + key.shift.y, 0}) : translation({0, height, 0}) * to_matrix(key.turn);
            continue;
        }
        const Bone& parent = figure.bones[static_cast<size_t>(bone.parent)];
        // A joint no motion names keeps the turn it was made with.
        const Mat4 local = moved ? translation(bone.origin + key.shift) * bone.rest * to_matrix(key.turn)
                                 : inverse_rigid(parent.bind) * bone.bind;
        result[static_cast<size_t>(index)] = result[static_cast<size_t>(bone.parent)] * local;
    }
    return result;
}

}  // namespace fl
