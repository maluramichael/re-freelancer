// What the INI files say about moving parts: which motion of a model runs all the time, and how guns look and move
// (docs/formate.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "assets/model.h"
#include "data/install.h"

namespace fl {

// [InternalFX] use_animation: a piece of equipment that keeps a part of its carrier moving. Motion by nickname, both
// in lower case.
std::map<std::string, std::string> load_lasting_motions(const Install& install);
// The same for every loadout that has such equipment.
std::map<std::string, std::vector<std::string>> load_loadout_motions(const Install& install);

// The outside of a piece of equipment that hangs on a ship: gun, launcher, dropper, thruster, shield generator.
struct EquipmentLook {
    std::string model;                   // resolved path
    std::vector<std::string> materials;  // resolved paths
    std::string connects = "hpconnect";  // its hardpoint that sits on the one of the ship, lower case
    std::string fires;                   // the motion of a shot, lower case, "" for none
    float turn_rate = 0;                 // radians per second
    bool aims = false;                   // a gun, launcher or dropper: it turns and kicks
    LodRanges lod_ranges;
};

// By lower-case nickname. What sits inside the ship (engine, power plant, scanner) is not in it, some of that names a
// model too.
std::map<std::string, EquipmentLook> load_equipment_looks(const Install& install);

}  // namespace fl
