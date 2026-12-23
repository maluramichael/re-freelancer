// The collision shape of a model in use: the convex hulls of its .sur, each part placed as its model part is.
#pragma once
#include <string>
#include <vector>

#include "assets/model.h"
#include "core/math.h"

namespace fl {

// A convex collision shape as planes: a point is inside if dot(normal, p) <= offset for all of them.
struct Solid {
    struct Plane {
        Vec3 normal;
        float offset = 0;
    };
    std::vector<Plane> planes;
    Vec3 center;
    float radius = 0;
};

// Empty (and a line in the log) if the file cannot be read.
std::vector<Solid> load_solids(const std::string& sur_path, const Model& model);

// How far along the segment (0..1, in model space) it meets one of them, 0 if it starts inside, -1 if it meets none.
float enters(const std::vector<Solid>& solids, Vec3 from, Vec3 to);

}  // namespace fl
