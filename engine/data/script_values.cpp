#include "data/script_values.h"

#include "core/text.h"

namespace fl {
namespace {

float number_at(const ScriptValue* table, size_t index, float fallback) {
    return table && index < table->items.size() ? static_cast<float>(table->items[index].number) : fallback;
}

}  // namespace

float number_in(const ScriptValue* table, const char* key, float fallback) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    return found ? static_cast<float>(found->number) : fallback;
}

Vec3 vector_in(const ScriptValue* table, const char* key, Vec3 fallback) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    if (!found) return fallback;
    return {number_at(found, 0, fallback.x), number_at(found, 1, fallback.y), number_at(found, 2, fallback.z)};
}

std::string text_in(const ScriptValue* table, const char* key) {
    const ScriptValue* found = table ? table->find(key) : nullptr;
    return found ? found->text : std::string();
}

bool is_kind(const ScriptValue* value, const char* name, int number) {
    if (!value) return false;
    return value->text.empty() ? value->number == number : same_name(value->text, name);
}

bool has_flag(const ScriptValue& table, const char* name, unsigned bit) {
    const ScriptValue* flags = table.find("flags");
    if (!flags) return false;
    if (flags->text.empty()) return (static_cast<unsigned>(flags->number) & bit) != 0;
    return ("+" + flags->text + "+").find("+" + std::string(name) + "+") != std::string::npos;
}

LitBy lit_by(const ScriptValue& entity) {
    return {static_cast<int>(number_in(&entity, "lt_grp", 0)), has_flag(entity, "LIT_AMBIENT", 2),
            has_flag(entity, "LIT_DYNAMIC", 4)};
}

// The rows of "orient" are the entity's own axes: only so do the cameras of the sets stand upright.
Mat4 placed(const ScriptValue* spatial) {
    Mat4 out = translation(vector_in(spatial, "pos", {}));
    const ScriptValue* orient = spatial ? spatial->find("orient") : nullptr;
    for (size_t axis = 0; orient && axis < 3 && axis < orient->items.size(); ++axis) {
        for (size_t row = 0; row < 3; ++row) {
            out.m[row][axis] = number_at(&orient->items[axis], row, row == axis ? 1.0f : 0.0f);
        }
    }
    return out;
}

bool operator==(const StageLight& a, const StageLight& b) {
    const auto same = [](Vec3 x, Vec3 y) { return x.x == y.x && x.y == y.y && x.z == y.z; };
    bool turned = true;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) turned = turned && a.turn.m[i][j] == b.turn.m[i][j];
    return turned && same(a.color, b.color) && same(a.ambient, b.ambient) && same(a.position, b.position) &&
           same(a.direction, b.direction) && same(a.attenuation, b.attenuation) && a.range == b.range &&
           a.theta == b.theta && a.phi == b.phi && a.group == b.group && a.directional == b.directional &&
           a.spot == b.spot && a.on == b.on && a.name == b.name;
}

void take_light(StageLight& light, const ScriptValue* props) {
    if (!props) return;
    if (const ScriptValue* on = props->find("on"))  // "Y" or "N", in other scripts 1 or 0
        light.on = on->text.empty() ? on->number != 0 : same_name(on->text, "Y");
    if (const ScriptValue* type = props->find("type")) {
        light.directional = is_kind(type, "L_DIRECT", 3);
        light.spot = is_kind(type, "L_SPOT", 2);
    }
    light.color = vector_in(props, "diffuse", light.color);
    light.ambient = vector_in(props, "ambient", light.ambient);
    light.direction = vector_in(props, "direction", light.direction);
    light.attenuation = vector_in(props, "atten", light.attenuation);
    light.range = number_in(props, "range", light.range);
    light.theta = number_in(props, "theta", light.theta);
    light.phi = number_in(props, "cutoff", light.phi);
}

void take_lens(StageCamera& camera, const ScriptValue* props) {
    camera.half_width_degrees = number_in(props, "fovh", camera.half_width_degrees);
    camera.aspect = number_in(props, "hvaspect", camera.aspect);
    camera.near_plane = number_in(props, "nearplane", camera.near_plane);
    camera.far_plane = number_in(props, "farplane", camera.far_plane);
}

}  // namespace fl
