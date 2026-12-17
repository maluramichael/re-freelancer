// What a ship can do in flight: shiparch.ini, plus engine and thruster of a loadout from DATA/EQUIPMENT.
#pragma once
#include <set>
#include <string>

#include "core/math.h"
#include "data/install.h"

namespace fl {

// The defaults are those of the starting ship (ge_fighter with ge_gf1_engine_01).
struct FlightStats {
    float mass = 100;
    float drag = 600;  // of ship and engine together; thrust / drag is the top speed
    float thrust = 48000;
    float reverse_share = 0.2f;  // of the thrust, for flying backwards
    float boost = 72000;         // the thruster (afterburner)
    float strafe = 20000;
    float cruise_charge = 5;           // seconds until the cruise engine runs
    Vec3 torque{24000, 24000, 58000};  // pitch, yaw, roll
    Vec3 angular_drag{15000, 15000, 35000};
    Vec3 inertia{2800, 2800, 1000};
    float camera_up = 6, camera_back = 22;  // the chase camera behind the ship
    int hold = 0;                           // room for goods
};

// What a loadout of the loadout files of Freelancer.ini mounts, nicknames in lower case. Throws std::runtime_error if
// it is unknown.
std::set<std::string> loadout_equipment(const Install& install, const std::string& nickname);

// Throws std::runtime_error for an unknown ship or loadout.
FlightStats load_flight_stats(const Install& install, const std::string& ship, const std::string& loadout);
// The same for a ship fitted by the player: the equipment is given, nicknames in lower case.
// Throws std::runtime_error for an unknown ship.
FlightStats load_flight_stats(const Install& install, const std::string& ship, const std::set<std::string>& equipment);

}  // namespace fl
