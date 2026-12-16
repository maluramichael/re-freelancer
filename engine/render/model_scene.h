// Turns a loaded model into draws, and frames it with a camera. The model and the libraries must outlive the scene.
#pragma once
#include "assets/material.h"
#include "assets/model.h"
#include "render/scene.h"

namespace fl {

// Appends the finest level of every part, placed by `world`.
void add_model(Scene& scene, const Model& model, const MaterialLibrary& materials, const Mat4& world);

// The model in the middle of the picture, seen from above and the side, turned by `angle` around its own middle.
Scene show_model(const Model& model, const MaterialLibrary& materials, float angle, float aspect);

}  // namespace fl
