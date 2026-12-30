// The light of a star system: [Ambient] and [LightSource] of its file.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "core/math.h"
#include "data/install.h"

namespace fl {

struct SystemLight {
    Vec3 position;
    Vec3 color;  // 0..1
    float range = 0;
    bool point = false;                          // "POINT", otherwise "DIRECTIONAL"
    Vec3 direction{0, 0, -1};                    // the way a directional light shines that has no curve
    Vec3 attenuation{1, 0, 0};                   // of a point light, as Direct3D has it: 1 / (a + b * d + c * d * d)
    std::vector<std::pair<float, float>> curve;  // atten_curve: strength over the distance, from nothing to the range

    // Share of its colour that is left at a distance. 1 without a curve.
    float strength(float distance) const;
};

struct SystemLights {
    Vec3 ambient;                     // 0..1
    std::vector<SystemLight> lights;  // the one with the longest range first
};

// Throws std::runtime_error for an unknown system and for a curve that igraph.ini does not have.
SystemLights load_system_lights(const Install& install, const std::string& system);

}  // namespace fl
