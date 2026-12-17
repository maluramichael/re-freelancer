// What the player may do just now. A story mission takes things away and gives them back; without one all is allowed.
#pragma once
#include <set>
#include <string>
#include <vector>

#include "core/text.h"

namespace fl {

struct Permits {
    bool dock = true;  // bases and jump gates
    std::vector<std::string> dock_except;
    bool lane = true;                      // getting on a trade lane
    std::vector<std::string> lane_except;  // the ring one may get on at, then the next one
    std::set<std::string> locked;          // docks that stay shut whatever else holds, lower case
    bool dock_maneuver = true;             // the order "dock" at all
    bool formation_maneuver = true;
    bool maneuvers_locked = false;  // the order under way cannot be changed

    bool may_dock(const std::string& nickname) const {
        if (locked.count(lower(nickname))) return false;
        if (dock) return true;
        for (const std::string& name : dock_except)
            if (same_name(name, nickname)) return true;
        return false;
    }
    bool may_board(const std::string& ring, const std::string& next) const {
        return lane || (lane_except.size() > 1 && same_name(lane_except[0], ring) && same_name(lane_except[1], next));
    }
};

}  // namespace fl
