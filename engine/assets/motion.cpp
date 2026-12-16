// The channel layout and the two packed quaternions as Librelancer reads them (MIT, Utf/Anm/Channel.cs).
#include "assets/motion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/text.h"

namespace fl {
namespace {

constexpr std::uint32_t kAngle = 0x1, kShift = 0x2, kFull = 0x4, kShort = 0x40, kHalfAngle = 0x80;
constexpr float kPi = 3.14159265f;

std::string text_of(const UtfNode* node) {
    if (!node) return "";
    size_t length = 0;
    while (length < node->data.size && node->data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(node->data.data), length);
}

Vec3 packed(ByteView data, size_t at) {
    return Vec3{static_cast<float>(data.read<std::int16_t>(at)), static_cast<float>(data.read<std::int16_t>(at + 2)),
                static_cast<float>(data.read<std::int16_t>(at + 4))} *
           (1.0f / 32767.0f);
}

Quat turn_at(ByteView data, size_t at, std::uint32_t flags) {
    if (flags & kFull)
        return {data.read<float>(at), data.read<float>(at + 4), data.read<float>(at + 8), data.read<float>(at + 12)};
    if (!(flags & (kShort | kHalfAngle))) return {};
    const Vec3 v = packed(data, at);
    const float square = dot(v, v);
    if (flags & kShort) return {std::sqrt(std::max(0.0f, 1 - square)), v.x, v.y, v.z};
    if (square <= 0) return {};
    // the length of v stands for the angle: a half turn at 1
    const float size = std::sqrt(square);
    const float sine = std::sin(kPi * size / 2);
    const Vec3 axis = v * (sine / size);
    return {std::sqrt(std::max(0.0f, 1 - sine * sine)), axis.x, axis.y, axis.z};
}

// One frame is: the time if the keys are not evenly spaced, angle or position, the turn.
std::vector<Key> read_channel(const UtfNode& channel) {
    const UtfNode* header = channel.child("Header");
    const UtfNode* frames = channel.child("Frames");
    if (!header || !frames) return {};
    const auto count = header->data.read<std::int32_t>(0);
    const auto interval = header->data.read<float>(4);
    const std::uint32_t flags = header->data.read<std::uint32_t>(8) & 0xFF;
    const size_t timed = interval < 0 ? 4 : 0;
    const size_t angle = flags & kAngle ? 4 : 0;
    const size_t shift = flags & kShift ? 12 : 0;
    const size_t turn = flags & kFull ? 16 : flags & (kShort | kHalfAngle) ? 6 : 0;
    const size_t stride = timed + angle + shift + turn;
    std::vector<Key> keys;
    if (count <= 0 || !stride || frames->data.size / stride < static_cast<size_t>(count)) return keys;
    for (size_t i = 0; i < static_cast<size_t>(count); ++i) {
        const ByteView frame = frames->data.slice(i * stride, stride);
        Key key;
        key.time = timed ? frame.read<float>(0) : interval * static_cast<double>(i);
        const size_t at = timed + angle;
        if (shift) key.shift = {frame.read<float>(at), frame.read<float>(at + 4), frame.read<float>(at + 8)};
        key.turn = turn_at(frame, at + shift, flags);
        keys.push_back(key);
    }
    return keys;
}

Motion read_motion(const UtfNode& script) {
    Motion motion;
    const UtfNode* height = script.child("Root height");
    if (height && height->data.size >= 4) motion.root_height = height->data.read<float>(0);
    for (const UtfNode& map : script.children) {
        const UtfNode* channel = map.child("Channel");
        if (!channel) continue;
        // a joint map names its child, the object map only the root
        const UtfNode* name = map.child("Child name") ? map.child("Child name") : map.child("Parent name");
        std::vector<Key> keys = read_channel(*channel);
        if (!keys.empty()) motion.bones[lower(text_of(name))] = std::move(keys);
    }
    return motion;
}

// Between two keys, the shorter way round.
Key sample(const std::vector<Key>& keys, double at) {
    const auto next = std::find_if(keys.begin(), keys.end(), [at](const Key& key) { return key.time > at; });
    if (next == keys.begin()) return keys.front();
    if (next == keys.end()) return keys.back();
    const Key& a = *(next - 1);
    const Key& b = *next;
    const auto t = static_cast<float>((at - a.time) / (b.time - a.time));
    const float side =
        a.turn.w * b.turn.w + a.turn.x * b.turn.x + a.turn.y * b.turn.y + a.turn.z * b.turn.z < 0 ? -t : t;
    Quat q{a.turn.w * (1 - t) + b.turn.w * side, a.turn.x * (1 - t) + b.turn.x * side,
           a.turn.y * (1 - t) + b.turn.y * side, a.turn.z * (1 - t) + b.turn.z * side};
    const float size = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (size > 0) q = {q.w / size, q.x / size, q.y / size, q.z / size};
    return {at, a.shift * (1 - t) + b.shift * t, q};
}

}  // namespace

Mat4 to_matrix(Quat q) {
    Mat4 m;
    m.m[0][0] = 1 - 2 * (q.y * q.y + q.z * q.z);
    m.m[0][1] = 2 * (q.x * q.y - q.z * q.w);
    m.m[0][2] = 2 * (q.x * q.z + q.y * q.w);
    m.m[1][0] = 2 * (q.x * q.y + q.z * q.w);
    m.m[1][1] = 1 - 2 * (q.x * q.x + q.z * q.z);
    m.m[1][2] = 2 * (q.y * q.z - q.x * q.w);
    m.m[2][0] = 2 * (q.x * q.z - q.y * q.w);
    m.m[2][1] = 2 * (q.y * q.z + q.x * q.w);
    m.m[2][2] = 1 - 2 * (q.x * q.x + q.y * q.y);
    return m;
}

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
