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
    int group = 0;  // "lt_grp"
};

struct StageFog {
    Vec3 color;
    float from = 0, to = 0;  // none if to <= from
};

struct Stage : Lighting {
    std::vector<StageModel> models;
    StageCamera camera;
    StageFog fog;
    std::map<std::string, Mat4> markers;  // places by lower-case name
};

// Throws std::runtime_error if a script is missing or damaged.
Stage load_stage(const Install& install, const Room& room);

// The light that reaches a point of a surface of that light group, each channel 0..1.
Vec3 light_at(const Lighting& lighting, Vec3 point, Vec3 normal, int group = 0);

// 0..1 for each part, as the renderers take it.
std::uint32_t argb(Vec3 colour);

}  // namespace fl
