// Computer pilots: pure functions from what they see to the controls and the trigger a player has. They fly by the same
// flight model as the player (game/flight.h) and keep no state of their own. The behaviour is our own design.
#pragma once
#include "core/math.h"
#include "data/flight_stats.h"
#include "game/flight.h"

namespace fl {

// The fire button and the point of the world the guns aim at (the mouse cursor of the player).
struct Trigger {
    bool fire = false;
    Vec3 aim;
    // One launch per press, each from every mount of its kind that is ready: missiles, torpedoes, mines,
    // countermeasures.
    bool missile = false, torpedo = false, mine = false, counter = false;
    int target = 0;      // the ship a missile is locked on, 0: the nearest enemy in front
    float interval = 0;  // of a computer pilot: seconds between two shots of a gun, 0: as fast as the gun can
};

struct Helm {
    Controls controls;
    Trigger trigger;
};

// Where to aim so that a shot of `shot_speed` meets the target. Shots carry the speed of the ship that fires them.
// The target itself if no shot can catch it.
Vec3 lead_point(const ShipState& shooter, const ShipState& target, float shot_speed);

// Pitch and yaw that bring the nose onto `point`.
Controls turn_towards(const ShipState& ship, Vec3 point);

// Flies to `point` and stops within `arrive` metres of it; far away with the cruise engine.
Controls fly_towards(const ShipState& ship, const FlightStats& stats, Vec3 point, float arrive);

// Holds a place beside the leader; `offset` is in the leader's own axes.
Controls keep_station(const ShipState& ship, const FlightStats& stats, const ShipState& leader, Vec3 offset);

// One ship attacking another.
struct Engagement {
    ShipState own;
    FlightStats flight;
    ShipState target;
    float target_radius = 10;
    float shot_speed = 0;   // of the own guns
    float range = 0;        // of the own guns
    bool breaking = false;  // what the last attack_run said
};

struct AttackRun {
    Helm helm;
    bool breaking = false;  // turning away to make a new pass; give it back next time
};

AttackRun attack_run(const Engagement& engagement);

}  // namespace fl
