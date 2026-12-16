// Particle effects (.ale, a UTF file): a library of nodes (emitters, appearances, fields) and of effects that wire them
// together, plus the frame animations of the texture libraries they draw with (docs/formate.md). Layout learned from
// Librelancer (MIT, src/LibreLancer/Utf/Ale, Utf/Mat/TexFrameAnimation.cs); the code is our own.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/utf.h"
#include "core/math.h"

namespace fl {

// The CRC by which an .ale file names properties, nodes and effects: as name_crc (assets/mesh.h), but case counts.
constexpr std::uint32_t ale_id(const char* text) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (; *text; ++text) {
        std::uint32_t entry = (crc ^ static_cast<std::uint8_t>(*text)) & 0xFFu;
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t shifted = (entry >> 1) | (entry & 0x80000000u);
            entry = (entry & 1u) ? 0xEDB88320u ^ shifted : shifted;
        }
        crc = (crc >> 8) ^ entry;
    }
    return ~crc;
}

// How a value moves from one key to the next; the numbers are those of the file.
enum class Ease : std::uint8_t { Step, Linear, In, Out, InOut, Auto };

// The value between `from` and `to` at `share` (0..1) of the way. Unknown kinds hold `from`.
float eased(Ease ease, float share, float from, float to);
inline Vec3 eased(Ease ease, float share, Vec3 from, Vec3 to) {
    return {eased(ease, share, from.x, to.x), eased(ease, share, from.y, to.y), eased(ease, share, from.z, to.z)};
}

// The first index whose `member` is above `value`, `items.size()` if there is none. `items` rises in that member.
template <class Item>
size_t first_above(const std::vector<Item>& items, float Item::* member, float value) {
    size_t index = 0;
    while (index < items.size() && items[index].*member <= value) ++index;
    return index;
}

// Keys over the age of a particle (or the time of the effect), in several sets for values of `sparam`, a second
// parameter the game feeds in (how hard an engine works, for example).
template <class T>
struct Keyed {
    struct Key {
        float at = 0;
        T value{};
    };
    struct Set {
        float sparam = 0;
        Ease ease = Ease::Linear;
        std::vector<Key> keys;

        T value(float when) const {
            if (keys.empty()) return T{};
            const size_t next = first_above(keys, &Key::at, when);
            if (next == 0) return keys.front().value;
            if (next == keys.size()) return keys.back().value;
            const Key &a = keys[next - 1], &b = keys[next];
            return eased(ease, (when - a.at) / (b.at - a.at), a.value, b.value);
        }
    };
    Ease ease = Ease::Linear;  // between the sets
    std::vector<Set> sets;

    T value(float sparam, float when) const {
        if (sets.empty()) return T{};
        const size_t next = first_above(sets, &Set::sparam, sparam);
        if (next == 0) return sets.front().value(when);
        if (next == sets.size()) return sets.back().value(when);
        const Set &a = sets[next - 1], &b = sets[next];
        return eased(ease, (sparam - a.sparam) / (b.sparam - a.sparam), a.value(when), b.value(when));
    }
};

using FloatKeys = Keyed<float>;
using ColorKeys = Keyed<Vec3>;  // red, green, blue, each 0..1

// A curve with a slope on both sides of every key, or a constant.
struct Curve {
    struct Key {
        float at = 0, value = 0;
        float in_slope = 0, out_slope = 0;
    };
    float sparam = 0;
    float constant = 0;  // without keys
    std::uint16_t loop = 0;
    std::vector<Key> keys;

    float value(float when) const;
};

struct CurveSet {
    Ease ease = Ease::Linear;  // between the curves
    std::vector<Curve> curves;

    float value(float sparam, float when) const;
};

// Where a node sits below its parent: moved, turned (degrees) and stretched, each over time.
struct EffectTransform {
    bool set = false;
    CurveSet move[3], turn[3], scale[3];

    Mat4 at(float sparam, float when) const;
};

struct EffectNode {
    std::string kind;  // the class, for example "FxConeEmitter"
    std::string name;
    EffectTransform transform;
    std::map<std::uint32_t, float> numbers;  // bool, int and float properties, by ale_id of their name
    std::map<std::uint32_t, std::string> texts;
    std::map<std::uint32_t, CurveSet> curves;
    std::map<std::uint32_t, FloatKeys> floats;
    std::map<std::uint32_t, ColorKeys> colors;
    std::uint32_t blend_source = 5, blend_target = 6;  // Direct3D blend factors

    float number(std::uint32_t id, float fallback) const;
    // Both 0 if the node does not say.
    float curve(std::uint32_t id, float sparam, float when) const;
    float keyed(std::uint32_t id, float sparam, float when) const;
    std::string text(std::uint32_t id) const;
};

// One node inside an effect. `flag` 1 marks the root the game attaches the effect by; `parent` is another part's
// `index`, anything unknown means none.
struct EffectPart {
    std::uint32_t flag = 0, node = 0, parent = 0, index = 0;
};

// An emitter feeds an appearance, or an appearance is pushed by a field.
struct EffectPair {
    std::uint32_t source = 0, target = 0;
};

struct EffectDef {
    std::string name;
    std::vector<EffectPart> parts;
    std::vector<EffectPair> pairs;
};

struct EffectFile {
    std::vector<EffectNode> nodes;
    std::vector<EffectDef> effects;

    // By ale_id of the name; nullptr if unknown.
    const EffectNode* node(std::uint32_t id) const;
    const EffectDef* effect(std::uint32_t id) const;
};

// Throws std::runtime_error if the file is not a readable effect file.
EffectFile parse_effects(const Utf& utf);

// The cells of an animated texture: `texture` n of the animation `name` is the library's texture "name_n". The
// rectangle counts from the top left of the picture.
struct FrameRect {
    int texture = 0;
    float left = 0, top = 0, right = 1, bottom = 1;
};

struct FrameAnimation {
    float fps = 0;
    std::vector<FrameRect> frames;
};

// By lower-case name; empty for a library without animations. Throws std::runtime_error on damaged data.
std::map<std::string, FrameAnimation> parse_frame_animations(const Utf& library);

}  // namespace fl
