#include "data/scene_script.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

// A kind is written as a constant's name or, in other scripts, as its number (docs/formate.md). -1: no number seen.
template <class Kind>
struct Constant {
    const char* name;
    int number;
    Kind kind;
};

constexpr Constant<SceneEntityKind> kEntityKinds[] = {
    {"COMPOUND", 1, SceneEntityKind::Model}, {"DEFORMABLE", 2, SceneEntityKind::Person},
    {"CAMERA", 3, SceneEntityKind::Camera},  {"MONITOR", 4, SceneEntityKind::Monitor},
    {"LIGHT", 5, SceneEntityKind::Light},    {"SOUND", 6, SceneEntityKind::Sound},
    {"MARKER", 7, SceneEntityKind::Marker},  {"SCENE", 9, SceneEntityKind::Scene},
};

constexpr Constant<SceneEventKind> kEventKinds[] = {
    {"SET_CAMERA", 2, SceneEventKind::Camera},
    {"START_SOUND", 3, SceneEventKind::Sound},
    {"START_SPATIAL_PROP_ANIM", 7, SceneEventKind::Move},
    {"ATTACH_ENTITY", 8, SceneEventKind::Attach},
    {"START_MOTION", 10, SceneEventKind::Motion},
    {"START_IK", 11, SceneEventKind::Reach},
    {"START_AUDIO_PROP_ANIM", 15, SceneEventKind::AudioChange},
    {"START_PATH_ANIMATION", -1, SceneEventKind::Path},
};

template <class Kind, size_t N>
Kind kind_of(const ScriptValue* value, const Constant<Kind> (&table)[N]) {
    if (value) {
        for (const Constant<Kind>& entry : table) {
            if (value->text.empty() ? value->number == entry.number : same_name(value->text, entry.name))
                return entry.kind;
        }
    }
    return Kind::Other;
}

std::string text_of(const ScriptValue& table, const char* key) {
    const ScriptValue* found = table.find(key);
    return found ? found->text : std::string();
}

double number_of(const ScriptValue& table, const char* key) {
    const ScriptValue* found = table.find(key);
    return found ? found->number : 0;
}

// { time, kind, { entity names }, { properties } }
SceneEvent read_event(const ScriptValue& value) {
    SceneEvent event;
    event.time = value.items[0].number;
    event.kind = kind_of(&value.items[1], kEventKinds);
    for (const ScriptValue& target : value.items[2].items) event.targets.push_back(target.text);
    if (value.items.size() > 3) event.props = value.items[3];
    event.duration = number_of(event.props, "duration");
    return event;
}

}  // namespace

const SceneEntity* SceneScript::entity(const std::string& name) const {
    for (const SceneEntity& candidate : entities) {
        if (same_name(candidate.name, name)) return &candidate;
    }
    return nullptr;
}

const SceneEntity* SceneScript::camera_at(double seconds) const {
    const SceneEntity* camera = nullptr;
    for (const SceneEvent& event : events) {
        if (event.time > seconds) break;
        if (event.kind != SceneEventKind::Camera) continue;
        for (const std::string& target : event.targets) {
            const SceneEntity* found = entity(target);
            if (found && found->kind == SceneEntityKind::Camera) camera = found;
        }
    }
    return camera;
}

SceneScript read_scene_script(const ScriptValue& script) {
    SceneScript out;
    out.length = number_of(script, "duration");
    if (const ScriptValue* entities = script.find("entities")) {
        for (const ScriptValue& value : entities->items) {
            out.entities.push_back({text_of(value, "entity_name"), text_of(value, "template_name"),
                                    kind_of(value.find("type"), kEntityKinds)});
        }
    }
    if (const ScriptValue* events = script.find("events")) {
        for (const ScriptValue& value : events->items) {
            if (value.items.size() >= 3) out.events.push_back(read_event(value));
        }
    }
    std::stable_sort(out.events.begin(), out.events.end(),
                     [](const SceneEvent& a, const SceneEvent& b) { return a.time < b.time; });
    return out;
}

}  // namespace fl
