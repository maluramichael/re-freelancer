// A .cmp (several parts joined together) or .3db (one part) model, in its resting pose (docs/formate.md).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/mesh.h"
#include "assets/utf.h"

namespace fl {

struct ModelPart {
    std::string name;
    Mat4 transform;               // part space to model space
    std::vector<MeshRef> levels;  // levels of detail, the finest first; empty for parts without a surface
};

struct Model {
    std::map<std::uint32_t, VMesh> meshes;  // by name_crc
    std::vector<ModelPart> parts;
};

// Throws std::runtime_error on damaged data, or if a part refers to triangles outside its mesh.
Model load_model(const Utf& utf);

// Sphere around the finest level of all parts, in model space.
void model_bounds(const Model& model, Vec3& center, float& radius);

}  // namespace fl
