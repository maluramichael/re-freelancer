// Layout learned from Librelancer (MIT, src/LibreLancer/Utf/Ale and Utf/Mat/TexFrameAnimation.cs), checked against
// every effect file of the game (tests/test_effects.cpp).
#include "assets/effect.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr std::uint16_t kRepeat = 16;

// The types a property can have; the top bit of the word holds the value of a bool.
enum class Kind : std::uint16_t {
    Bool = 0x001,
    Int = 0x002,
    Float = 0x003,
    Text = 0x103,
    Blend = 0x104,
    Transform = 0x105,
    FloatKeys = 0x200,
    ColorKeys = 0x201,
    Curves = 0x202,
};

struct Cursor {
    ByteView data;
    size_t pos = 0;

    template <class T>
    T read() {
        const T value = data.read<T>(pos);
        pos += sizeof(T);
        return value;
    }

    // Length, the characters with their zero, padded to an even length.
    std::string name() {
        const size_t length = read<std::uint16_t>();
        const ByteView raw = data.slice(pos, length);
        pos += length + (length & 1);
        size_t end = 0;
        while (end < raw.size && raw.data[end]) ++end;
        return std::string(reinterpret_cast<const char*>(raw.data), end);
    }

    size_t left() const { return pos < data.size ? data.size - pos : 0; }
};

void read_value(Cursor& in, float& value) {
    value = in.read<float>();
}

void read_value(Cursor& in, Vec3& value) {
    value.x = in.read<float>();
    value.y = in.read<float>();
    value.z = in.read<float>();
}

template <class T>
Keyed<T> read_keyed(Cursor& in) {
    Keyed<T> result;
    result.ease = static_cast<Ease>(in.read<std::uint8_t>());
    result.sets.resize(in.read<std::uint8_t>());
    for (typename Keyed<T>::Set& set : result.sets) {
        set.sparam = in.read<float>();
        set.ease = static_cast<Ease>(in.read<std::uint8_t>());
        set.keys.resize(in.read<std::uint8_t>());
        for (typename Keyed<T>::Key& key : set.keys) {
            key.at = in.read<float>();
            read_value(in, key.value);
        }
    }
    return result;
}

Curve read_curve(Cursor& in) {
    Curve curve;
    curve.sparam = in.read<float>();
    curve.constant = in.read<float>();
    curve.loop = in.read<std::uint16_t>();
    curve.keys.resize(in.read<std::uint16_t>());
    for (Curve::Key& key : curve.keys) {
        key.at = in.read<float>();
        key.value = in.read<float>();
        key.in_slope = in.read<float>();
        key.out_slope = in.read<float>();
    }
    return curve;
}

CurveSet read_curves(Cursor& in) {
    CurveSet set;
    set.ease = static_cast<Ease>(in.read<std::uint8_t>());
    set.curves.resize(in.read<std::uint8_t>());
    for (Curve& curve : set.curves) curve = read_curve(in);
    return set;
}

EffectTransform read_transform(Cursor& in) {
    EffectTransform transform;
    in.pos += 3;  // the same three bytes in every file
    transform.set = in.read<std::uint8_t>() != 0;
    if (!transform.set) return transform;
    for (CurveSet* group : {transform.move, transform.turn, transform.scale})
        for (int axis = 0; axis < 3; ++axis) group[axis] = read_curves(in);
    return transform;
}

void read_property(Cursor& in, std::uint16_t type, EffectNode& node) {
    const auto id = in.read<std::uint32_t>();
    switch (static_cast<Kind>(type & 0x7FFF)) {
        case Kind::Bool:
            node.numbers[id] = (type & 0x8000) ? 1.0f : 0.0f;
            break;
        case Kind::Int:
            node.numbers[id] = static_cast<float>(in.read<std::uint32_t>());
            break;
        case Kind::Float:
            node.numbers[id] = in.read<float>();
            break;
        case Kind::Text:
            node.texts[id] = in.name();
            break;
        case Kind::Blend:
            node.blend_source = in.read<std::uint32_t>();
            node.blend_target = in.read<std::uint32_t>();
            break;
        case Kind::Transform:
            node.transform = read_transform(in);
            break;
        case Kind::FloatKeys:
            node.floats[id] = read_keyed<float>(in);
            break;
        case Kind::ColorKeys:
            node.colors[id] = read_keyed<Vec3>(in);
            break;
        case Kind::Curves:
            node.curves[id] = read_curves(in);
            break;
        default:
            throw std::runtime_error("unknown effect property type " + std::to_string(type & 0x7FFF));
    }
}

std::vector<EffectNode> read_nodes(ByteView data) {
    Cursor in{data};
    in.read<float>();  // version, 1.1 in every file
    const auto count = in.read<std::uint32_t>();
    std::vector<EffectNode> nodes;
    for (std::uint32_t i = 0; i < count; ++i) {
        EffectNode node;
        node.kind = in.name();
        for (auto type = in.read<std::uint16_t>(); type != 0; type = in.read<std::uint16_t>())
            read_property(in, type, node);
        node.name = node.text(ale_id("Node_Name"));
        nodes.push_back(std::move(node));
    }
    return nodes;
}

EffectDef read_effect(Cursor& in, float version) {
    EffectDef effect;
    effect.name = in.name();
    if (version > 1.05f) in.pos += 4 * sizeof(float);  // version 1.1 carries four unused numbers
    const auto part_count = in.read<std::uint32_t>();
    for (std::uint32_t i = 0; i < part_count; ++i) {
        EffectPart part;
        part.flag = in.read<std::uint32_t>();
        part.node = in.read<std::uint32_t>();
        part.parent = in.read<std::uint32_t>();
        part.index = in.read<std::uint32_t>();
        effect.parts.push_back(part);
    }
    // Some files count more pairs than they hold.
    const size_t pair_count = std::min<size_t>(in.read<std::uint32_t>(), in.left() / 8);
    effect.pairs.resize(pair_count);
    for (EffectPair& pair : effect.pairs) {
        pair.source = in.read<std::uint32_t>();
        pair.target = in.read<std::uint32_t>();
    }
    return effect;
}

std::vector<EffectDef> read_effects(ByteView data) {
    Cursor in{data};
    const float version = in.read<float>();
    const auto count = in.read<std::uint32_t>();
    std::vector<EffectDef> effects;
    effects.reserve(std::min<size_t>(count, in.left() / 10));  // an effect takes more than ten bytes
    for (std::uint32_t i = 0; i < count; ++i) effects.push_back(read_effect(in, version));
    return effects;
}

FrameAnimation read_animation(const UtfNode& node, const UtfNode& rects) {
    constexpr size_t kRect = 5 * sizeof(float);  // texture, u1, v1, u2, v2
    if (rects.data.size % kRect != 0) throw std::runtime_error("damaged frame rects");
    FrameAnimation animation;
    if (const UtfNode* fps = node.child("FPS")) animation.fps = fps->data.read<float>(0);
    for (size_t at = 0; at < rects.data.size; at += kRect) {
        const auto value = [&](size_t index) { return rects.data.read<float>(at + index * sizeof(float)); };
        // The file counts v from the bottom, as Librelancer has it: read so, the explosions go from flash to smoke.
        animation.frames.push_back({to_int(value(0)), value(1), 1 - value(2), value(3), 1 - value(4)});
    }
    return animation;
}

}  // namespace

float eased(Ease ease, float share, float from, float to) {
    float part = 0;
    switch (ease) {
        case Ease::Linear:
            part = share;
            break;
        case Ease::In:
            part = share * share;
            break;
        case Ease::Out:
            part = 1 - (1 - share) * (1 - share);
            break;
        case Ease::InOut:
            part = share * share * (3 - 2 * share);
            break;
        case Ease::Auto:
            part = from > to ? 1 - (1 - share) * (1 - share) : share * share;
            break;
        default:
            break;  // Step and unknown numbers
    }
    return from + (to - from) * part;
}

float Curve::value(float when) const {
    if (keys.empty()) return constant;
    const float end = keys.back().at;
    if (when >= end) {
        if (loop != kRepeat || end <= 0) return keys.back().value;
        when = std::fmod(when, end);
    }
    const size_t next = first_above(keys, &Key::at, when);
    if (next == 0) return keys.front().value;
    if (next == keys.size()) return keys.back().value;
    const Key &a = keys[next - 1], &b = keys[next];
    // Cubic Hermite with the slope that leaves `a` and the one that arrives at `b`.
    const float span = b.at - a.at, t = (when - a.at) / span, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * a.value + (t3 - 2 * t2 + t) * span * a.out_slope + (3 * t2 - 2 * t3) * b.value +
           (t3 - t2) * span * b.in_slope;
}

float CurveSet::value(float sparam, float when) const {
    if (curves.empty()) return 0;
    const size_t next = first_above(curves, &Curve::sparam, sparam);
    if (next == 0) return curves.front().value(when);
    if (next == curves.size()) return curves.back().value(when);
    const Curve &a = curves[next - 1], &b = curves[next];
    return eased(ease, (sparam - a.sparam) / (b.sparam - a.sparam), a.value(when), b.value(when));
}

Mat4 EffectTransform::at(float sparam, float when) const {
    if (!set) return {};
    constexpr float kDegrees = 3.14159265f / 180;
    Mat4 stretch;
    for (int i = 0; i < 3; ++i) stretch.m[i][i] = std::max(0.00001f, scale[i].value(sparam, when));
    const Vec3 offset{move[0].value(sparam, when), move[1].value(sparam, when), move[2].value(sparam, when)};
    return translation(offset) * rotation_z(turn[2].value(sparam, when) * kDegrees) *
           rotation_y(turn[1].value(sparam, when) * kDegrees) * rotation_x(turn[0].value(sparam, when) * kDegrees) *
           stretch;
}

float EffectNode::number(std::uint32_t id, float fallback) const {
    const auto found = numbers.find(id);
    return found == numbers.end() ? fallback : found->second;
}

float EffectNode::curve(std::uint32_t id, float sparam, float when) const {
    const auto found = curves.find(id);
    return found == curves.end() ? 0 : found->second.value(sparam, when);
}

float EffectNode::keyed(std::uint32_t id, float sparam, float when) const {
    const auto found = floats.find(id);
    return found == floats.end() ? 0 : found->second.value(sparam, when);
}

std::string EffectNode::text(std::uint32_t id) const {
    const auto found = texts.find(id);
    return found == texts.end() ? std::string() : found->second;
}

const EffectNode* EffectFile::node(std::uint32_t id) const {
    for (const EffectNode& candidate : nodes)
        if (ale_id(candidate.name.c_str()) == id) return &candidate;
    return nullptr;
}

const EffectDef* EffectFile::effect(std::uint32_t id) const {
    for (const EffectDef& candidate : effects)
        if (ale_id(candidate.name.c_str()) == id) return &candidate;
    return nullptr;
}

EffectFile parse_effects(const Utf& utf) {
    const UtfNode* library = utf.root().find("ALEffectLib/ALEffectLib");
    const UtfNode* nodes = utf.root().find("AlchemyNodeLibrary/AlchemyNodeLibrary");
    if (!library || !nodes) throw std::runtime_error("not an effect file");
    return {read_nodes(nodes->data), read_effects(library->data)};
}

std::map<std::string, FrameAnimation> parse_frame_animations(const Utf& library) {
    std::map<std::string, FrameAnimation> result;
    const UtfNode* textures = library.root().child("texture library");
    if (!textures) return result;
    for (const UtfNode& node : textures->children)
        if (const UtfNode* rects = node.child("Frame rects"))
            result.emplace(lower(node.name), read_animation(node, *rects));
    return result;
}

}  // namespace fl
