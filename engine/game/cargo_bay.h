// The cargo bay of a ship that throws something out: the door opens, a crate leaves through it, the door closes. The
// rules and numbers are those of the original (docs/original.md). No window, no game data needed.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "data/loot.h"
#include "data/ships.h"
#include "game/flight.h"
#include "game/loot.h"
#include "game/moving.h"

namespace fl {

class CargoBay {
public:
    void set(Bay bay);  // of another ship; what waited is gone, see give_back
    const Bay& bay() const { return bay_; }

    void throw_out(const std::string& item, int count);
    // One tick; returns the crate that leaves in it, if one does (at most one, count 0 for none).
    Crate step(const ShipState& ship);
    // What has not left yet goes back into the hold.
    void give_back(std::map<std::string, int>& cargo) const;
    void shut();  // at once, and nothing waits any more

    bool busy() const { return !waiting_.empty(); }
    bool open() const { return open_; }       // opening or open
    double door() const { return door_.at; }  // seconds into the motion of the door
    // While the door is not told to close the shield is off; a ship without a door keeps it.
    bool shield_off() const { return open_ && bay_.length > 0; }
    std::vector<std::string> take_sounds();  // nicknames, since the last call

private:
    void sound(const std::string& nickname);

    Bay bay_;
    std::vector<Drop> waiting_;
    Door door_;
    bool open_ = false;
    double clearance_ = 0;  // until the next crate may leave or the door closes
    Dice dice_{5952};
    std::vector<std::string> sounds_;
};

}  // namespace fl
