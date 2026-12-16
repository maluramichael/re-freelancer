#include "data/stage.h"

#include <algorithm>
#include <stdexcept>

#include "core/files.h"
#include "core/text.h"
#include "data/script.h"

namespace fl {
namespace {

float number_at(const ScriptValue* table, size_t index, float fallback) {
    return table && index < table->items.size() ? static_cast<float>(table->items[index].number) : fallback;
}

float number_of(const ScriptValue* table, const char* key, float fallback) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    return found ? static_cast<float>(found->number) : fallback;
}

Vec3 vector_of(const ScriptValue* table, const char* key, Vec3 fallback) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    if (!found) return fallback;
    return {number_at(found, 0, fallback.x), number_at(found, 1, fallback.y), number_at(found, 2, fallback.z)};
}

std::string text_of(const ScriptValue* table, const char* key) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    return found ? found->text : std::string();
}

// Kinds are written as a constant's name or, in other scripts, as its number (docs/formate.md).
bool is_kind(const ScriptValue* value, const char* name, int number) {
    if (!value) return false;
    return value->text.empty() ? value->number == number : same_name(value->text, name);
}

// The rows of "orient" are the entity's own axes: only so do the cameras of the sets stand upright.
Mat4 placed(const ScriptValue* spatial) {
    Mat4 out = translation(vector_of(spatial, "pos", {}));
    const ScriptValue* orient = spatial ? spatial->find("orient") : nullptr;
    for (size_t axis = 0; orient && axis < 3 && axis < orient->items.size(); ++axis) {
        for (size_t row = 0; row < 3; ++row) {
            out.m[row][axis] = number_at(&orient->items[axis], row, row == axis ? 1.0f : 0.0f);
        }
    }
    return out;
}

// Values a script does not give stay as they are: animations only name what they change.
void take_light(StageLight& light, const ScriptValue* props) {
    const std::string on = text_of(props, "on");
    if (!on.empty()) light.on = same_name(on, "Y");
    const ScriptValue* type = props ? props->find("type") : nullptr;
    if (type) light.directional = is_kind(type, "L_DIRECT", 3);
    light.color = vector_of(props, "diffuse", light.color);
    light.attenuation = vector_of(props, "atten", light.attenuation);
    light.range = number_of(props, "range", light.range);
}

void take_entity(Stage& stage, const Room& room, const ScriptValue& entity) {
    const ScriptValue* type = entity.find("type");
    const std::string name = text_of(&entity, "entity_name");
    const ScriptValue* spatial = entity.find("spatialprops");
    if (is_kind(type, "COMPOUND", 1)) {
        stage.models.push_back({name, lower(text_of(&entity, "template_name")), placed(spatial)});
    } else if (is_kind(type, "MARKER", 7)) {
        stage.markers[lower(name)] = placed(spatial);
    } else if (is_kind(type, "SCENE", 9)) {
        const Vec3 ambient = vector_of(&entity, "ambient", {});
        stage.ambient = stage.ambient + ambient * (1.0f / 255.0f);
    } else if (is_kind(type, "CAMERA", 3) && same_name(name, room.camera)) {
        const ScriptValue* props = entity.find("cameraprops");
        StageCamera& camera = stage.camera;
        camera.world = placed(spatial);
        camera.half_width_degrees = number_of(props, "fovh", camera.half_width_degrees);
        camera.aspect = number_of(props, "hvaspect", camera.aspect);
        camera.near_plane = number_of(props, "nearplane", camera.near_plane);
        camera.far_plane = number_of(props, "farplane", camera.far_plane);
    } else if (is_kind(type, "LIGHT", 5)) {
        const ScriptValue* props = entity.find("lightprops");
        const Mat4 world = placed(spatial);
        StageLight light;
        light.name = name;
        light.position = transform_point(world, {});
        light.direction = transform_direction(world, vector_of(props, "direction", {0, 0, 1}));
        take_light(light, props);
        stage.lights.push_back(light);
    }
}

// An event is { time, kind, { entity names }, { properties } }. Only what holds from the start is taken, and what
// an event is about shows in its properties.
void take_event(Stage& stage, const ScriptValue& event) {
    if (event.items.size() < 4 || event.items[0].number > 0) return;
    const ScriptValue& props = event.items[3];
    if (const ScriptValue* fog = props.find("fogprops")) {
        if (!same_name(text_of(fog, "fogon"), "Y")) return;
        stage.fog.color = vector_of(fog, "fogcolor", {}) * (1.0f / 255.0f);
        stage.fog.from = number_of(fog, "fogstart", 0);
        stage.fog.to = number_of(fog, "fogend", 0);
    }
    const ScriptValue* light_props = props.find("lightprops");
    if (!light_props || event.items[2].items.empty()) return;
    // the first name is the light, a second one the light it is animated towards
    for (StageLight& light : stage.lights) {
        if (same_name(light.name, event.items[2].items[0].text)) take_light(light, light_props);
    }
}

void take_script(Stage& stage, const Install& install, const Room& room, const std::string& name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) throw std::runtime_error("missing game file: " + name);
    const ScriptValue script = parse_script(read_file(path));
    if (const ScriptValue* entities = script.find("entities")) {
        for (const ScriptValue& entity : entities->items) take_entity(stage, room, entity);
    }
    if (const ScriptValue* events = script.find("events")) {
        for (const ScriptValue& event : events->items) take_event(stage, event);
    }
}

}  // namespace

Stage load_stage(const Install& install, const Room& room) {
    Stage stage;
    take_script(stage, install, room, room.set_script);
    for (const std::string& name : room.ambient) take_script(stage, install, room, name);
    return stage;
}

Vec3 light_at(const Stage& stage, Vec3 point, Vec3 normal) {
    Vec3 sum = stage.ambient;
    for (const StageLight& light : stage.lights) {
        if (!light.on) continue;
        Vec3 towards = light.direction * -1.0f;
        float strength = 1;
        if (!light.directional) {
            towards = light.position - point;
            const float distance = length(towards);
            const Vec3 a = light.attenuation;
            const float falloff = a.x + a.y * distance + a.z * distance * distance;
            strength = distance > light.range || falloff <= 0 ? 0.0f : std::min(1.0f, 1.0f / falloff);
        }
        sum = sum + light.color * (strength * std::max(0.0f, dot(normal, normalize(towards))));
    }
    return {std::clamp(sum.x, 0.0f, 1.0f), std::clamp(sum.y, 0.0f, 1.0f), std::clamp(sum.z, 0.0f, 1.0f)};
}

}  // namespace fl
