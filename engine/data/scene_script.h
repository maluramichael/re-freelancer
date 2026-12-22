// A scene script as something to play: what it is made of, what happens when, and which camera looks.
#pragma once
#include <string>
#include <vector>

#include "data/script.h"

namespace fl {

enum class SceneEntityKind { Model, Person, Camera, Monitor, Light, Sound, Marker, Scene, Other };

enum class SceneEventKind { Camera, Sound, AudioChange, Motion, Reach, Move, Attach, Path, Other };

struct SceneEntity {
    std::string name;
    std::string template_name;
    SceneEntityKind kind = SceneEntityKind::Other;
};

struct SceneEvent {
    double time = 0;  // seconds after the start
    double duration = 0;
    SceneEventKind kind = SceneEventKind::Other;
    std::vector<std::string> targets;  // entity names
    ScriptValue props;
};

struct SceneScript {
    double length = 0;  // the "duration" of the script, seconds
    std::vector<SceneEntity> entities;
    std::vector<SceneEvent> events;  // by time, equal times as written

    // Ignores case. nullptr if there is none.
    const SceneEntity* entity(const std::string& name) const;
    // The camera the latest camera event up to `seconds` picks, nullptr before the first one.
    const SceneEntity* camera_at(double seconds) const;
};

SceneScript read_scene_script(const ScriptValue& script);

}  // namespace fl
