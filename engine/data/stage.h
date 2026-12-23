// What a set scene puts into a room: models, the camera, lights and fog, read from its scripts.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/math.h"
#include "data/room.h"
#include "data/script_values.h"

namespace fl {

struct StageModel {
    std::string name;   // of the entity
    std::string petal;  // template name, lower case
    Mat4 world;
};

struct StageLight {
    std::string name;
    Vec3 color;  // 0..1
    Vec3 position;
    Vec3 direction{0, 0, 1};  // where a directional light shines to
    Vec3 attenuation{1, 0, 0};
    float range = 0;
    bool directional = false;
    bool on = true;
};

struct StageFog {
    Vec3 color;
    float from = 0, to = 0;  // none if to <= from
};

struct Stage {
    std::vector<StageModel> models;
    std::vector<StageLight> lights;
    StageCamera camera;
    StageFog fog;
    Vec3 ambient;                         // 0..1
    std::map<std::string, Mat4> markers;  // places by lower-case name
};

// Throws std::runtime_error if a script is missing or damaged.
Stage load_stage(const Install& install, const Room& room);

// The light that reaches a point of a surface, each channel 0..1.
Vec3 light_at(const Stage& stage, Vec3 point, Vec3 normal);

// 0..1 for each part, as the renderers take it.
std::uint32_t argb(Vec3 colour);

}  // namespace fl
