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

void take_lens(StageCamera& camera, const ScriptValue* props) {
    camera.half_width_degrees = number_in(props, "fovh", camera.half_width_degrees);
    camera.aspect = number_in(props, "hvaspect", camera.aspect);
    camera.near_plane = number_in(props, "nearplane", camera.near_plane);
    camera.far_plane = number_in(props, "farplane", camera.far_plane);
}

}  // namespace fl
