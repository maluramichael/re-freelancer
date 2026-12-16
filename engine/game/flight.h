// How one ship moves: forces against drag, torques against angular drag, the cruise engine. Knows no system.
#pragma once
#include "core/math.h"
#include "data/flight_stats.h"

namespace fl {

// Time comes in fixed ticks, so that a run gives the same result every time.
constexpr float kTick = 1.0f / 60;

// What a player presses; the autopilot uses the same.
struct Controls {
    float pitch = 0, yaw = 0, roll = 0;  // -1..1: nose up, nose right, right wing down
    float strafe = 0;                    // -1..1, to the right
    float throttle = 0;                  // -1..1: close or open the throttle
    bool thruster = false;               // held
    bool reverse = false;                // held: brake, then backwards
    bool toggle_cruise = false;          // pressed now
    bool toggle_engine = false;          // pressed now: engine off, the ship drifts
};

struct ShipState {
    Vec3 position;
    Mat4 rotation;  // no translation; the nose points along -Z
    Vec3 velocity;
    Vec3 spin;  // radians per second, in the ship's own axes
    float throttle = 0;
    float cruise = -1;  // seconds since switched on, -1 off
    bool drifting = false;
};

// Assumption: the speed of the cruise engine is not in the INI files; 300 m/s is what players know from the original.
constexpr float kCruiseSpeed = 300;

inline Vec3 forward_of(const ShipState& ship) {
    return transform_direction(ship.rotation, {0, 0, -1});
}
inline bool cruising(const ShipState& ship, const FlightStats& stats) {
    return ship.cruise >= stats.cruise_charge;
}

// One tick of kTick.
void fly(ShipState& ship, const Controls& controls, const FlightStats& stats);

}  // namespace fl
