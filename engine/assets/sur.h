// .sur, the collision shapes beside a model: per part a set of convex hulls. A part belongs to the model part whose
// name has its CRC; 0 is the whole of a model without parts.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "core/byte_view.h"
#include "core/math.h"

namespace fl {

// Points are in the space of the containing part.
struct SurHull {
    std::uint32_t id = 0;  // the part or hardpoint the shape came from
    std::vector<Vec3> points;
    std::vector<std::array<std::uint16_t, 3>> triangles;  // counter-clockwise seen from outside
};

struct SurPart {
    std::uint32_t id = 0;
    bool fixed = true;
    std::vector<SurHull> hulls;
};

// Throws std::runtime_error on damaged data.
std::vector<SurPart> parse_sur(ByteView data);

}  // namespace fl
