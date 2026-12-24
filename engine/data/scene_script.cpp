#include "data/scene_script.h"

#include <algorithm>
#include <cstdlib>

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
    {"COMPOUND", 1, SceneEntityKind::Model},    {"DEFORMABLE", 2, SceneEntityKind::Person},
    {"CAMERA", 3, SceneEntityKind::Camera},     {"MONITOR", 4, SceneEntityKind::Monitor},
    {"LIGHT", 5, SceneEntityKind::Light},       {"SOUND", 6, SceneEntityKind::Sound},
    {"MARKER", 7, SceneEntityKind::Marker},     {"SCENE", 9, SceneEntityKind::Scene},
    {"MOTION_PATH", 11, SceneEntityKind::Path}, {"PSYS", 13, SceneEntityKind::Effect},
};

constexpr Constant<SceneEventKind> kEventKinds[] = {
    {"SET_CAMERA", 2, SceneEventKind::Camera},
    {"START_SOUND", 3, SceneEventKind::Sound},
    {"START_LIGHT_PROP_ANIM", 4, SceneEventKind::LightChange},
    {"START_CAMERA_PROP_ANIM", 5, SceneEventKind::Lens},
    {"START_PATH_ANIMATION", 6, SceneEventKind::Path},
    {"START_SPATIAL_PROP_ANIM", 7, SceneEventKind::Move},
    {"ATTACH_ENTITY", 8, SceneEventKind::Attach},
    {"CONNECT_HARDPOINTS", 9, SceneEventKind::Connect},
    {"START_MOTION", 10, SceneEventKind::Motion},
    {"START_IK", 11, SceneEventKind::Reach},
    {"START_PSYS", 13, SceneEventKind::Effect},
    {"START_PSYS_PROP_ANIM", 14, SceneEventKind::EffectChange},
    {"START_AUDIO_PROP_ANIM", 15, SceneEventKind::AudioChange},
    {"START_FLR_HEIGHT_ANIM", 18, SceneEventKind::Floor},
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

// "flags" are names joined by +, or a number.
bool has_flag(const ScriptValue& table, const char* name, unsigned bit) {
    const ScriptValue* flags = table.find("flags");
    if (!flags) return false;
    if (flags->text.empty()) return (static_cast<unsigned>(flags->number) & bit) != 0;
    return ("+" + flags->text + "+").find("+" + std::string(name) + "+") != std::string::npos;
}

// "OPEN, {x,y,z}, {w,x,y,z}, {x,y,z}, ...": a place and a turn for each point.
std::vector<ScenePathPoint> read_path(const std::string& text) {
    std::vector<float> numbers;
    for (size_t open = text.find('{'); open != std::string::npos; open = text.find('{', open + 1)) {
        const char* at = text.c_str() + open + 1;
        for (char* end = nullptr;; at = end + 1) {
            numbers.push_back(std::strtof(at, &end));
            if (end == at) numbers.pop_back();
            if (end == at || *end != ',') break;
        }
    }
    std::vector<ScenePathPoint> path;
    for (size_t i = 0; i + 7 <= numbers.size(); i += 7) {
        const float* n = &numbers[i];
        path.push_back({{n[0], n[1], n[2]}, {n[3], n[4], n[5], n[6]}});
    }
    return path;
}

SceneEntity read_entity(const ScriptValue& value) {
    SceneEntity entity;
    entity.name = text_in(&value, "entity_name");
    entity.template_name = text_in(&value, "template_name");
    entity.kind = kind_of(value.find("type"), kEntityKinds);
    entity.camera.world = placed(value.find("spatialprops"));
    take_lens(entity.camera, value.find("cameraprops"));
    entity.floor = number_in(value.find("compoundprops"), "floor_height", 0);
    entity.hidden = text_in(&value, "flags").find("HIDDEN") != std::string::npos;
    entity.still = lower(text_in(value.find("userprops"), "Priority")).find("monitor_static") == 0;
    entity.sparam = number_in(value.find("psysprops"), "sparam", 0);
    const ScriptValue* user = value.find("userprops");
    entity.anchor = user && user->find("main_object");
    entity.path = read_path(text_in(value.find("pathprops"), "path_data"));
    entity.group = static_cast<int>(number_in(&value, "lt_grp", 0));
    if (entity.kind == SceneEntityKind::Light) {
        entity.reference = has_flag(value, "REFERENCE", 1);
        entity.light.name = entity.name;
        entity.light.group = entity.group;
        take_light(entity.light, value.find("lightprops"));
    }
    if (entity.kind == SceneEntityKind::Scene)
        entity.light.ambient = vector_in(&value, "ambient", {}) * (1.0f / 255.0f);
    if (entity.kind == SceneEntityKind::Sound) {
        const ScriptValue* audio = value.find("audioprops");
        entity.level = {number_in(audio, "attenuation", 0), number_in(audio, "pan", 0)};
        entity.near_by = number_in(audio, "dmin", 50);
        entity.far_off = number_in(audio, "dmax", 1000);
        entity.reference = has_flag(value, "REFERENCE", 1);
        entity.spatial = has_flag(value, "SPATIAL", 2);
    }
    return entity;
}

// { time, kind, { entity names }, { properties } }
SceneEvent read_event(const ScriptValue& value) {
    SceneEvent event;
    event.time = value.items[0].number;
    event.kind = kind_of(&value.items[1], kEventKinds);
    for (const ScriptValue& target : value.items[2].items) event.targets.push_back(target.text);
    if (value.items.size() > 3) event.props = value.items[3];
    event.duration = number_in(&event.props, "duration", 0);
    event.loops = event.kind == SceneEventKind::Sound && has_flag(event.props, "LOOP", 8);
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
    const bool choice = std::any_of(entities.begin(), entities.end(), [](const SceneEntity& e) {
        return e.kind == SceneEntityKind::Monitor && !e.still;
    });
    const SceneEntity* camera = nullptr;
    for (const SceneEvent& event : events) {
        if (event.time > seconds) break;
        if (event.kind != SceneEventKind::Camera) continue;
        const SceneEntity* monitor = event.targets.empty() ? nullptr : entity(event.targets.front());
        if (choice && monitor && monitor->still) continue;
        for (const std::string& target : event.targets) {
            const SceneEntity* found = entity(target);
            if (found && found->kind == SceneEntityKind::Camera) camera = found;
        }
    }
    return camera;
}

SceneScript read_scene_script(const ScriptValue& script) {
    SceneScript out;
    out.length = number_in(&script, "duration", 0);
    if (const ScriptValue* entities = script.find("entities")) {
        for (const ScriptValue& value : entities->items) out.entities.push_back(read_entity(value));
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
