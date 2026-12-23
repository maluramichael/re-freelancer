// Ship archetypes from DATA/SHIPS/shiparch.ini.
#pragma once
#include <string>
#include <vector>

#include "data/install.h"
#include "data/scenery.h"

namespace fl {

struct ShipArch {
    std::string nickname;
    std::string model;                   // resolved path of the .cmp
    std::vector<std::string> materials;  // resolved paths of the material libraries
    std::string cockpit;                 // resolved path of the cockpit's .ini, "" if the ship has none
    std::vector<float> lod_ranges;
};

// Throws std::runtime_error if the game has no such ship or a file of it is missing.
ShipArch find_ship(const Install& install, const std::string& nickname);

// Its model with the material libraries. Throws std::runtime_error on damaged files.
std::unique_ptr<Asset> load_ship_asset(const ShipArch& ship);

}  // namespace fl
