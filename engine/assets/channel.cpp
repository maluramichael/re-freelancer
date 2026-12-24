// The channel layout and the two packed quaternions as Librelancer reads them (MIT, Utf/Anm/Channel.cs).
#include "assets/channel.h"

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
        if (angle) key.angle = frame.read<float>(timed);
        const size_t at = timed + angle;
        if (shift) key.shift = {frame.read<float>(at), frame.read<float>(at + 4), frame.read<float>(at + 8)};
        key.turn = turn_at(frame, at + shift, flags);
        keys.push_back(key);
    }
    return keys;
}

}  // namespace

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
        if (keys.empty()) continue;
        motion.length = std::max(motion.length, keys.back().time);
        motion.bones[lower(text_of(name))] = std::move(keys);
    }
    return motion;
}

Key sample(const std::vector<Key>& keys, double at, bool around) {
    const auto next = std::find_if(keys.begin(), keys.end(), [at](const Key& key) { return key.time > at; });
    if (next == keys.begin()) return keys.front();
    if (next == keys.end()) return keys.back();
    const Key& a = *(next - 1);
    const Key& b = *next;
    const auto t = static_cast<float>((at - a.time) / (b.time - a.time));
    float turned = b.angle - a.angle;
    if (around && std::fabs(turned) > 1.5f * kPi) turned -= std::copysign(2 * kPi, turned);
    const float side =
        a.turn.w * b.turn.w + a.turn.x * b.turn.x + a.turn.y * b.turn.y + a.turn.z * b.turn.z < 0 ? -t : t;
    Quat q{a.turn.w * (1 - t) + b.turn.w * side, a.turn.x * (1 - t) + b.turn.x * side,
           a.turn.y * (1 - t) + b.turn.y * side, a.turn.z * (1 - t) + b.turn.z * side};
    const float size = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (size > 0) q = {q.w / size, q.x / size, q.y / size, q.z / size};
    return {at, a.angle + turned * t, a.shift * (1 - t) + b.shift * t, q};
}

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

Quat to_quaternion(const Mat4& t) {
    const auto& m = t.m;
    Quat q{1 + m[0][0] + m[1][1] + m[2][2], m[2][1] - m[1][2], m[0][2] - m[2][0], m[1][0] - m[0][1]};
    if (m[0][0] + m[1][1] + m[2][2] <= 0) {  // near half a turn: begin with the largest axis
        if (m[0][0] >= m[1][1] && m[0][0] >= m[2][2])
            q = {m[2][1] - m[1][2], 1 + m[0][0] - m[1][1] - m[2][2], m[0][1] + m[1][0], m[0][2] + m[2][0]};
        else if (m[1][1] >= m[2][2])
            q = {m[0][2] - m[2][0], m[0][1] + m[1][0], 1 + m[1][1] - m[0][0] - m[2][2], m[1][2] + m[2][1]};
        else
            q = {m[1][0] - m[0][1], m[0][2] + m[2][0], m[1][2] + m[2][1], 1 + m[2][2] - m[0][0] - m[1][1]};
    }
    const float size = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return {q.w / size, q.x / size, q.y / size, q.z / size};
}

Quat slerp(Quat a, Quat b, float t) {
    float cosine = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (cosine < 0) {
        b = {-b.w, -b.x, -b.y, -b.z};
        cosine = -cosine;
    }
    float s = 1 - t;
    if (cosine < 0.9999f) {
        const float angle = std::acos(cosine);
        s = std::sin((1 - t) * angle) / std::sin(angle);
        t = std::sin(t * angle) / std::sin(angle);
    }
    const Quat q{a.w * s + b.w * t, a.x * s + b.x * t, a.y * s + b.y * t, a.z * s + b.z * t};
    const float size = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return {q.w / size, q.x / size, q.y / size, q.z / size};
}

}  // namespace fl
