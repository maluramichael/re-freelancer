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

std::vector<Mat4> pose(const Figure& figure, const std::vector<Layer>& layers) {
    std::vector<Mat4> result = bind_pose(figure);
    if (layers.empty()) return result;
    float height = 0;
    for (const Layer& layer : layers)
        if (layer.motion->root_height > 0) height = layer.motion->root_height;
    for (const int index : figure.order) {
        const Bone& bone = figure.bones[static_cast<size_t>(index)];
        Key key;
        bool moved = false;
        for (auto layer = layers.rbegin(); layer != layers.rend() && !moved; ++layer) {
            const auto channel = layer->motion->bones.find(bone.name);
            moved = channel != layer->motion->bones.end();
            if (moved) key = sample(channel->second, layer->at);
        }
        if (bone.parent < 0) {
            result[static_cast<size_t>(index)] = translation({0, height, 0}) * to_matrix(key.turn);
            continue;
        }
        const Bone& parent = figure.bones[static_cast<size_t>(bone.parent)];
        // A joint no motion names keeps the turn it was made with.
        const Mat4 local =
            moved ? translation(bone.origin + key.shift) * to_matrix(key.turn) : inverse_rigid(parent.bind) * bone.bind;
        result[static_cast<size_t>(index)] = result[static_cast<size_t>(bone.parent)] * local;
    }
    return result;
}

}  // namespace fl
