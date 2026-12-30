#include "game/scene_path.h"

#include <algorithm>
#include <array>

namespace fl {
namespace {

constexpr int kSamples = 16;  // to a stretch, for its length (thorn.dll 0x06f22030)

using Stretch = std::array<Vec3, 4>;

// The points around the stretch from `at` to the next one. The ends count twice (thorn.dll 0x06f22500).
Stretch stretch(const std::vector<ScenePathPoint>& path, int at) {
    const int last = static_cast<int>(path.size()) - 1;
    const auto place = [&](int i) { return path[static_cast<size_t>(std::clamp(i, 0, last))].place; };
    return {place(at - 1), place(at), place(at + 1), place(at + 2)};
}

// Catmull-Rom from the second to the third of four points (thorn.dll 0x06f21000).
Vec3 between(const Stretch& p, float t) {
    const Vec3 a = p[0], b = p[1], c = p[2], d = p[3];
    return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * 0.5f;
}

// The length from the start of the stretch to each sample.
std::array<float, kSamples + 1> lengths(const Stretch& p) {
    std::array<float, kSamples + 1> out{};
    Vec3 before = p[1];
    for (size_t i = 1; i < out.size(); ++i) {
        const Vec3 now = between(p, static_cast<float>(i) / kSamples);
        out[i] = out[i - 1] + length(now - before);
        before = now;
    }
    return out;
}

}  // namespace

// Even speed along the whole path, however far its points are apart (thorn.dll 0x06f22630, 0x06f230b0). The original
// turns with a squad (0x06f21770), here it is a slerp from point to point.
Mat4 along_path(const std::vector<ScenePathPoint>& path, float share) {
    const auto at = [&](size_t i) { return translation(path[i].place) * to_matrix(path[i].turn); };
    if (path.empty()) return {};
    if (share <= 0) return at(0);
    if (share >= 1) return at(path.size() - 1);
    float whole = 0;
    std::vector<float> starts{0};
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        whole += lengths(stretch(path, static_cast<int>(i))).back();
        starts.push_back(whole);
    }
    if (whole <= 0) return at(0);
    const float gone = share * whole;
    const auto after = std::upper_bound(starts.begin() + 1, starts.end() - 1, gone);
    const auto i = static_cast<size_t>(after - starts.begin()) - 1;
    const Stretch points = stretch(path, static_cast<int>(i));
    const auto samples = lengths(points);
    const auto sample = static_cast<size_t>(std::upper_bound(samples.begin() + 1, samples.end() - 1, gone - starts[i]) -
                                            samples.begin() - 1);
    const float step = samples[sample + 1] - samples[sample];
    const float part = step > 0 ? std::min(1.0f, (gone - starts[i] - samples[sample]) / step) : 0;
    const float t = (static_cast<float>(sample) + part) / kSamples;
    return translation(between(points, t)) * to_matrix(slerp(path[i].turn, path[i + 1].turn, t));
}

}  // namespace fl
