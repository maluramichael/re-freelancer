// The rocks around a place: the cube of an asteroid field, repeated on a grid. The same cube of the grid always holds
// the same rocks, so what is seen is what is hit.
#pragma once
#include <vector>

#include "core/math.h"
#include "game/sector.h"

namespace fl {

struct PlacedRock {
    const RockKind* kind = nullptr;
    Vec3 position;
    Mat4 world;
};

// Rocks of cubes whose middle is within `reach` of `at`, never further than a field fills.
std::vector<PlacedRock> rocks_near(const Sector& sector, Vec3 at, float reach);

}  // namespace fl
