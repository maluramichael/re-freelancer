// A scene script as something to play: what it is made of, what happens when, and which camera looks.
#pragma once
#include <string>
#include <vector>

#include "assets/channel.h"
#include "data/script_values.h"

namespace fl {

enum class SceneEntityKind { Model, Person, Camera, Monitor, Light, Sound, Marker, Scene, Path, Effect, Other };

enum class SceneEventKind {
    Camera,
    Sound,
    AudioChange,
    Lens,
    Path,
    Move,
    Attach,
    Connect,
    Motion,
    Reach,
    Floor,
    LightChange,
    Effect,        // a particle effect starts
    EffectChange,  // what it is fed changes
    Other
};

// A point of a path, in the space of its entity.
struct ScenePathPoint {
    Vec3 place;
    Quat turn;
};

// How loud a sound is: decibels, 0 or below, and the side. A pan of 20 takes 20 decibels off the left side, one of -20
// off the right side.
struct SceneLevel {
    float attenuation = 0, pan = 0;
};

struct SceneEntity {
    std::string name;
    std::string template_name;
    SceneEntityKind kind = SceneEntityKind::Other;
    StageCamera camera;  // where the entity is at the start; the rest only counts for a camera
    float floor = 0;     // of a person: the height they stand on
    bool hidden = false;
    int group = 0;  // "lt_grp": lit by the lights of the same one
    // Of a light, without its place; of the scene, only its ambient counts.
    StageLight light;
    // Names what is there already: the light of the set, or a sound that is never heard.
    bool reference = false;
    float sparam = 0;  // of a particle effect: the value it is fed at the start
    // Stands for the object the mission hangs the script on: it is wherever that one is.
    bool anchor = false;
    // A monitor whose cuts are for slow computers: the same scene from cameras that stand still.
    bool still = false;
    std::vector<ScenePathPoint> path;
    // Of a sound; the template is its nickname.
    SceneLevel level;
    bool spatial = false;            // heard from where it is, full up to `near_by`, no quieter beyond `far_off`
    float near_by = 0, far_off = 0;  // metres
};

struct SceneEvent {
    double time = 0;  // seconds after the start
    double duration = 0;
    SceneEventKind kind = SceneEventKind::Other;
    std::vector<std::string> targets;  // entity names
    bool loops = false;                // of a sound: the file starts over until the duration is up
    ScriptValue props;
};

struct SceneScript {
    double length = 0;  // the "duration" of the script, seconds
    std::vector<SceneEntity> entities;
    std::vector<SceneEvent> events;  // by time, equal times as written

    // Ignores case. nullptr if there is none.
    const SceneEntity* entity(const std::string& name) const;
    // The camera the latest camera event up to `seconds` picks, nullptr before the first one. The cuts of a still
    // monitor count only in a script without another one.
    const SceneEntity* camera_at(double seconds) const;
};

SceneScript read_scene_script(const ScriptValue& script);

}  // namespace fl
