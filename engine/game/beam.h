// A laser shot as a streak: ribbons that face the camera, built from the [BeamSpear] and [BeamBolt] values of
// beam_effects.ini. The picture is our own reading of those numbers (docs/formate.md), drawn added to what is behind.
#pragma once
#include <cstdint>
#include <vector>

#include "assets/mesh.h"
#include "core/math.h"
#include "data/arsenal.h"

namespace fl {

constexpr size_t kBeamQuads = 16;  // most a beam is made of

// Four vertices per quad, from the head (the tip, in front) back along `direction`, turned to face `eye`.
std::vector<Vertex> beam_vertices(const BeamStyle& style, Vec3 head, Vec3 direction, Vec3 eye);

// Six indices per quad of kBeamQuads, for every beam_vertices result.
const std::uint16_t* beam_indices();

// How far back from its head the beam reaches.
float beam_length(const BeamStyle& style);

}  // namespace fl
