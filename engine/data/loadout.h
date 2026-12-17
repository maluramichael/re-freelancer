// One piece of equipment on a ship: what the dealer sells and mounts, what the save keeps and the fight shoots with.
#pragma once
#include <string>

namespace fl {

// Nicknames in lower case. A hardpoint of "" is the inside of the ship: engine, power plant, scanner, tractor.
struct Mounted {
    std::string item, hardpoint;
};

}  // namespace fl
