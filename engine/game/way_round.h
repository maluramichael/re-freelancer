// A way past everything solid between two places of a sector, for an order that has the ship standing against
// something and for a ship on its way into a formation.
#pragma once
#include <functional>
#include <vector>

#include "game/sector.h"

namespace fl {

// The points to fly to one after another, the last one is `to`; empty if none was found or `to` lies in a wall. What
// `open` says yes to (by index) is not in the way. Rocks of asteroid fields are not looked at.
std::vector<Vec3> way_round(const Sector& sector, Vec3 from, Vec3 to, const std::function<bool(int)>& open);

// Whether a ship gets straight from one place to the other, with a little room to spare.
bool way_is_free(const Sector& sector, Vec3 from, Vec3 to, const std::function<bool(int)>& open);

}  // namespace fl
