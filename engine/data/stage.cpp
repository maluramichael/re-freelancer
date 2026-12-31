#include "data/stage.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "core/files.h"
#include "core/text.h"
#include "data/script_values.h"

namespace fl {
namespace {

constexpr float kHalfDegree = 3.14159265f / 360.0f;  // radians in half a degree

enum class CameraUse { SetLens, BackgroundDepth };

struct CameraSource {
    const std::string& name;
    CameraUse use = CameraUse::BackgroundDepth;
};

void take_entity(Stage& stage, const CameraSource& camera, const ScriptValue& entity) {
    const ScriptValue* type = entity.find("type");
    const std::string name = text_in(&entity, "entity_name");
    const ScriptValue* spatial = entity.find("spatialprops");
    if (is_kind(type, "COMPOUND", 1)) {
        stage.models.push_back({name, lower(text_in(&entity, "template_name")), placed(spatial), lit_by(entity)});
    } else if (is_kind(type, "MARKER", 7)) {
        stage.markers[lower(name)] = placed(spatial);
    } else if (is_kind(type, "SCENE", 9)) {
        const Vec3 ambient = vector_in(&entity, "ambient", {});
        stage.ambient = stage.ambient + ambient * (1.0f / 255.0f);
    } else if (is_kind(type, "CAMERA", 3) && !camera.name.empty() && same_name(name, camera.name)) {
        const ScriptValue* props = entity.find("cameraprops");
        if (camera.use == CameraUse::SetLens) {
            stage.camera.world = placed(spatial);
            take_lens(stage.camera, props);
        } else {
            // The room's sky can sit beyond its set camera's far plane.
            stage.camera.far_plane = std::max(stage.camera.far_plane, number_in(props, "farplane", 0));
        }
    } else if (is_kind(type, "LIGHT", 5)) {
        StageLight light;
        light.name = name;
        light.turn = placed(spatial);
        light.position = transform_point(light.turn, {});
        light.group = lit_by(entity).group;
        take_light(light, entity.find("lightprops"));
        stage.lights.push_back(light);
    }
}

// An event is { time, kind, { entity names }, { properties } }. Only what holds from the start is taken, and what
// an event is about shows in its properties.
void take_event(Stage& stage, const ScriptValue& event) {
    if (event.items.size() < 4 || event.items[0].number > 0) return;
    const ScriptValue& props = event.items[3];
    if (const ScriptValue* fog = props.find("fogprops")) {
        if (!same_name(text_in(fog, "fogon"), "Y")) return;
        stage.fog.color = vector_in(fog, "fogcolor", {}) * (1.0f / 255.0f);
        stage.fog.from = number_in(fog, "fogstart", 0);
        stage.fog.to = number_in(fog, "fogend", 0);
    }
    const ScriptValue* light_props = props.find("lightprops");
    if (!light_props || event.items[2].items.empty()) return;
    // the first name is the light, a second one the light it is animated towards
    for (StageLight& light : stage.lights) {
        if (same_name(light.name, event.items[2].items[0].text)) take_light(light, light_props);
    }
}

void take_script(Stage& stage, const Install& install, const std::string& name, const CameraSource& camera) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) missing_file(name);
    const ScriptValue script = parse_script(read_file(path));
    if (const ScriptValue* entities = script.find("entities")) {
        for (const ScriptValue& entity : entities->items) take_entity(stage, camera, entity);
    }
    if (const ScriptValue* events = script.find("events")) {
        for (const ScriptValue& event : events->items) take_event(stage, event);
    }
}

// The share of a spot's light at an angle whose cosine to its axis is `along`: D3D's cone with a falloff of 1.
float in_cone(const StageLight& light, float along) {
    const float inner = std::cos(light.theta * kHalfDegree), outer = std::cos(light.phi * kHalfDegree);
    if (along >= inner) return 1;
    return along <= outer ? 0.0f : (along - outer) / (inner - outer);
}

}  // namespace

Stage load_stage(const Install& install, const Room& room) {
    Stage stage;
    // The named room camera comes from the set script (common.dll 0x06275bb0).
    take_script(stage, install, room.set_script, {room.camera, CameraUse::SetLens});
    for (const std::string& name : room.ambient) take_script(stage, install, name, {room.camera});
    // The traffic of a city would hang still in the air: of its scripts everything but the ships.
    for (const std::string& name : room.traffic) {
        const size_t shown = stage.models.size();
        take_script(stage, install, name, {room.camera});
        stage.models.resize(shown);
    }
    return stage;
}

Vec3 light_at(const Lighting& lighting, Vec3 point, Vec3 normal, LitBy by) {
    Vec3 sum = by.ambient ? lighting.ambient : Vec3{};
    for (const StageLight& light : lighting.lights) {
        if (!by.lights || !light.on || light.group != by.group) continue;
        const Vec3 aim = normalize(transform_direction(light.turn, light.direction));
        Vec3 towards = aim * -1.0f;
        float strength = 1;
        if (!light.directional) {
            const Vec3 to_light = light.position - point;
            const float distance = length(to_light);
            const Vec3 a = light.attenuation;
            const float falloff = a.x + a.y * distance + a.z * distance * distance;
            strength = distance > light.range || falloff <= 0 ? 0.0f : std::min(1.0f, 1.0f / falloff);
            towards = normalize(to_light);
            if (light.spot) strength *= in_cone(light, -dot(aim, towards));
        }
        sum = sum + (light.color * std::max(0.0f, dot(normal, towards)) + light.ambient) * strength;
    }
    return {std::clamp(sum.x, 0.0f, 1.0f), std::clamp(sum.y, 0.0f, 1.0f), std::clamp(sum.z, 0.0f, 1.0f)};
}

std::uint32_t argb(Vec3 colour) {
    const auto channel = [](float value) { return static_cast<std::uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255); };
    return 0xFF000000u | channel(colour.x) << 16 | channel(colour.y) << 8 | channel(colour.z);
}

}  // namespace fl
