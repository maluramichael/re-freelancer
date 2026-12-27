// What the tables of a scene script have in common: numbers, vectors, places and lenses by their keys.
#pragma once
#include <string>
#include <vector>

#include "core/math.h"
#include "data/script.h"

namespace fl {

struct StageCamera {
    Mat4 world;  // looks along its -Z
    float half_width_degrees = 30;
    float aspect = 1.85f;  // width to height the angle is meant for
    float near_plane = 0.2f, far_plane = 5000;
};

// A light of a set or of a scene, as D3D would take it.
struct StageLight {
    std::string name;
    Vec3 color;    // 0..1, strongest on a surface that faces the light
    Vec3 ambient;  // 0..1, reaches a surface whichever way it faces
    Vec3 position;
    Mat4 turn;                // of its entity
    Vec3 direction{0, 0, 1};  // in the entity's space: where a directional light or a spot shines to
    Vec3 attenuation{1, 0, 0};
    float range = 0;
    float theta = 180, phi = 180;  // of a spot, full angles in degrees: full light inside theta, none beyond phi
    int group = 0;                 // "lt_grp": only what has the same one is lit
    bool directional = false;
    bool spot = false;
    bool on = true;
};

bool operator==(const StageLight& a, const StageLight& b);

struct Lighting {
    std::vector<StageLight> lights;
    Vec3 ambient;  // 0..1, for what is LitBy::ambient
};

// What of a Lighting reaches an entity (freelancer.exe 0x0044ae80).
struct LitBy {
    int group = 0;        // "lt_grp"
    bool ambient = true;  // "LIT_AMBIENT"
    bool lights = true;   // "LIT_DYNAMIC": the lights of its group, with their own ambient part
};

// "lightprops". Values a table does not give stay as they are: animations only name what they change.
void take_light(StageLight& light, const ScriptValue* props);

// A table that is missing, or has no such key, gives the fallback.
float number_in(const ScriptValue* table, const char* key, float fallback);
Vec3 vector_in(const ScriptValue* table, const char* key, Vec3 fallback);
std::string text_in(const ScriptValue* table, const char* key);

// Kinds are written as a constant's name or, in other scripts, as its number (docs/formate.md).
bool is_kind(const ScriptValue* value, const char* name, int number);

// "flags" are names joined by +, or a number.
bool has_flag(const ScriptValue& table, const char* name, unsigned bit);

LitBy lit_by(const ScriptValue& entity);

// "spatialprops": a place and the turn there.
Mat4 placed(const ScriptValue* spatial);

// "cameraprops"; what they do not name stays.
void take_lens(StageCamera& camera, const ScriptValue* props);

}  // namespace fl
