// What the tables of a scene script have in common: numbers, vectors, places and lenses by their keys.
#pragma once
#include <string>

#include "core/math.h"
#include "data/script.h"

namespace fl {

struct StageCamera {
    Mat4 world;  // looks along its -Z
    float half_width_degrees = 30;
    float aspect = 1.85f;  // width to height the angle is meant for
    float near_plane = 0.2f, far_plane = 5000;
};

// A table that is missing, or has no such key, gives the fallback.
float number_in(const ScriptValue* table, const char* key, float fallback);
Vec3 vector_in(const ScriptValue* table, const char* key, Vec3 fallback);
std::string text_in(const ScriptValue* table, const char* key);

// Kinds are written as a constant's name or, in other scripts, as its number (docs/formate.md).
bool is_kind(const ScriptValue* value, const char* name, int number);

// "spatialprops": a place and the turn there.
Mat4 placed(const ScriptValue* spatial);

// "cameraprops"; what they do not name stays.
void take_lens(StageCamera& camera, const ScriptValue* props);

}  // namespace fl
