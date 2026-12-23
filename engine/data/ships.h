// Ship archetypes from DATA/SHIPS/shiparch.ini.
#pragma once
#include <string>
#include <vector>

#include "data/install.h"
#include "data/scenery.h"

namespace fl {

// The cargo bay of a ship. The names come from shiparch.ini; bay_of finds the rest in the model.
struct Bay {
    std::string motion;             // bay_door_anim, lower case, "" if nothing moves
    std::string opens, closes;      // the sounds of the door
    std::string surface, external;  // the hardpoints a crate leaves from and towards
    float length = 0;               // of the motion, seconds
    Vec3 mouth;                     // where a crate leaves, in the ship's space
    Vec3 way{0, -1, 0};             // and where to
};

struct ShipArch {
    std::string nickname;
    std::string model;                   // resolved path of the .cmp
    std::vector<std::string> materials;  // resolved paths of the material libraries
    std::string cockpit;                 // resolved path of the cockpit's .ini, "" if the ship has none
    std::vector<float> lod_ranges;
    Bay bay;  // as the file has it, see bay_of
};

// Throws std::runtime_error if the game has no such ship or a file of it is missing.
ShipArch find_ship(const Install& install, const std::string& nickname);

// Its model with the material libraries. Throws std::runtime_error on damaged files.
std::unique_ptr<Asset> load_ship_asset(const ShipArch& ship);

// The bay with the length of its motion and its place. Without the two hardpoints crates leave the middle downwards,
// as in the original.
Bay bay_of(const ShipArch& ship, const Model& model);

}  // namespace fl
