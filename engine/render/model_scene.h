// Turns a loaded model into draws, and frames it with a camera. The model and the libraries must outlive the scene.
#pragma once
#include "assets/material.h"
#include "assets/model.h"
#include "render/scene.h"

namespace fl {

// Where a model stands and how its parts are moved.
struct Posed {
    Mat4 world;
    ModelPose pose;
};

// Appends the visible parts that are not broken off, in the level of detail for their distance.
void add_model(Scene& scene, const Model& model, const MaterialLibrary& materials, const Posed& at);
// At rest.
inline void add_model(Scene& scene, const Model& model, const MaterialLibrary& materials, const Mat4& world) {
    add_model(scene, model, materials, Posed{world, {}});
}

// The model in the middle of the picture, seen from above and the side, turned by `angle` around its own middle.
Scene show_model(const Model& model, const MaterialLibrary& materials, float angle, float aspect);

}  // namespace fl
