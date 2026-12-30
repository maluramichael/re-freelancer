#include "data/system_lights.h"

#include <algorithm>
#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "data/universe.h"

namespace fl {
namespace {

Vec3 triple(const IniSection& section, const char* name, Vec3 otherwise) {
    const std::vector<float> values = numbers(section, name);
    return values.size() < 3 ? otherwise : Vec3{values[0], values[1], values[2]};
}

Vec3 colour(const IniSection& section) {
    return triple(section, "color", {}) * (1.0f / 255.0f);
}

std::vector<std::pair<float, float>> read_curve(const Install& install, const std::string& name) {
    for (const IniSection& section : parse_ini(read_file(data_file(install, "igraph")))) {
        if (!same_name(section.name, "IGraph") || !same_name(text_value(section, "nickname"), name)) continue;
        std::vector<std::pair<float, float>> curve;
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "point") && entry.values.size() >= 2)
                curve.emplace_back(number(entry.values[0]), number(entry.values[1]));
        if (!curve.empty()) return curve;
    }
    throw std::runtime_error("igraph.ini has no curve " + name);
}

SystemLight read_light(const Install& install, const IniSection& section) {
    SystemLight light;
    light.position = triple(section, "pos", {});
    light.color = colour(section);
    const std::vector<float> range = numbers(section, "range");
    if (!range.empty()) light.range = range[0];
    light.point = same_name(text_value(section, "type"), "POINT");
    light.direction = normalize(triple(section, "direction", light.direction));
    light.attenuation = triple(section, "attenuation", light.attenuation);
    const std::string curve = text_value(section, "atten_curve");
    if (!curve.empty()) light.curve = read_curve(install, curve);
    return light;
}

}  // namespace

float SystemLight::strength(float distance) const {
    if (curve.empty()) return 1;
    const float share = range > 0 ? std::clamp(distance / range, 0.0f, 1.0f) : 1.0f;
    const float at = curve.front().first + share * (curve.back().first - curve.front().first);
    for (size_t i = 1; i < curve.size(); ++i) {
        const auto& [from, low] = curve[i - 1];
        const auto& [to, high] = curve[i];
        if (at <= to && to > from) return low + (high - low) * (at - from) / (to - from);
    }
    return curve.back().second;
}

SystemLights load_system_lights(const Install& install, const std::string& system) {
    SystemLights found;
    for (const IniSection& section : read_system(install, system)) {
        if (same_name(section.name, "Ambient")) found.ambient = colour(section);
        // ponytail: "color_curve" is left out, two flickering lamps in the lair of the last mission have one.
        if (same_name(section.name, "LightSource")) found.lights.push_back(read_light(install, section));
    }
    std::stable_sort(found.lights.begin(), found.lights.end(),
                     [](const SystemLight& a, const SystemLight& b) { return a.range > b.range; });
    return found;
}

}  // namespace fl
