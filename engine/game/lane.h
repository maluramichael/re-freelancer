// Riding a trade lane, for every ship that does: from ring to ring until the lane ends or the next ring is broken.
#pragma once
#include <set>
#include <string>
#include <vector>

#include "game/flight.h"
#include "game/sector.h"

namespace fl {

constexpr float kLaneSpeed = 2500;  // assumption, like the cruise speed
constexpr float kExitSpeed = 80;    // out of a lane or a dock

enum class Way { Onwards, Back };  // along next_ring or prev_ring

struct LaneRide {
    int ring = -1;  // the ring flown to
    int from = -1;  // where one got on
    Way way = Way::Onwards;
};

struct LaneStep {
    std::vector<int> passed;  // rings reached in this tick
    bool left = false;        // the last of them is where the ride ended
};

using BrokenRings = std::set<std::string>;  // nicknames in lower case

int ring_after(const Sector& sector, int ring, Way way);  // -1 at the end
// Gets on at `ring`, towards the side the nose points to. false if the lane leads nowhere from here.
bool board_lane(const Sector& sector, int ring, const ShipState& ship, LaneRide& ride);
LaneStep ride_lane(const Sector& sector, const BrokenRings& broken, LaneRide& ride, ShipState& ship);

}  // namespace fl
