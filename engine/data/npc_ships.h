// The ships computer pilots fly, from DATA/MISSIONS/npcships.ini.
#pragma once
#include <map>
#include <set>
#include <string>

#include "data/install.h"

namespace fl {

// One [NPCShipArch]; all names in lower case.
struct NpcShip {
    std::string arch, loadout, pilot;
    std::set<int> ranks;          // the d<n> words of npc_class
    std::set<std::string> kinds;  // every word of npc_class
};

// Every ship of the file by nickname, empty without the file. Throws std::runtime_error if it cannot be read.
std::map<std::string, NpcShip> load_npc_ships(const Install& install);

}  // namespace fl
