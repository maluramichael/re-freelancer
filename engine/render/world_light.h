// What light of a star system reaches an object in it.
#pragma once
#include <vector>

#include "assets/model.h"
#include "data/fields.h"
#include "data/system_lights.h"
#include "render/scene.h"

namespace fl {

// An object as a ball around its place.
struct LitPlace {
    Vec3 position;
    float radius = 0;
};

// Of a model in the world.
LitPlace place_of(const Model& model, const Mat4& world);

// As freelancer.exe does it for every object (0x005554d0): the ambient light, in a nebula on the way to the nebula's,
// and up to four lights, those with the longest range first. A light with a curve has one direction and strength for
// the whole object.
SceneLighting lighting_at(const SystemLights& system, const std::vector<Nebula>& nebulae, const LitPlace& place);

}  // namespace fl
