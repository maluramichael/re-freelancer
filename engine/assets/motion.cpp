#include "assets/motion.h"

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

}  // namespace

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
