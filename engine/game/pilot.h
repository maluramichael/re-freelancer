// The autopilot: flies to a base with what a player has, the orders dock and goto. It picks trade lanes where they are
// faster and jump gates where the base is in another system. No teleport.
#pragma once
#include <string>

#include "data/install.h"
#include "game/space.h"

namespace fl {

class Pilot {
public:
    // Throws std::runtime_error for an unknown base.
    Pilot(const Install& install, const std::string& base);

    // Gives the next order when the ship has none; call it before every tick.
    void think(Space& space);

    const std::string& base() const { return base_; }
    const std::string& system() const { return system_; }  // of the base

private:
    Install install_;
    std::string base_, system_;
};

}  // namespace fl
