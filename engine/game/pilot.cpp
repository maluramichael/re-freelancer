#include "game/pilot.h"

#include <deque>
#include <map>
#include <stdexcept>

#include "data/universe.h"
#include "game/lane.h"

#include "core/text.h"

namespace fl {
namespace {

// The object in `from` that leads one jump closer to `to`, "" if there is no way. Breadth first over the gates.
std::string next_gate(const Install& install, const std::string& from, const std::string& to) {
    std::map<std::string, std::string> first{{lower(from), ""}};
    std::deque<std::string> open{from};
    while (!open.empty()) {
        const std::string system = open.front();
        open.pop_front();
        for (const SystemObject& object : load_system(install, system).objects) {
            if (object.goto_system.empty() || first.count(lower(object.goto_system))) continue;
            const std::string gate = same_name(system, from) ? object.nickname : first[lower(system)];
            if (same_name(object.goto_system, to)) return gate;
            first[lower(object.goto_system)] = gate;
            open.push_back(object.goto_system);
        }
    }
    return "";
}

}  // namespace

Pilot::Pilot(Install install, const std::string& base) : install_(std::move(install)), base_(base) {
    const std::map<std::string, Base> bases = load_bases(install_);
    const auto found = bases.find(lower(base));
    if (found == bases.end()) throw std::runtime_error("unknown base: " + base);
    system_ = found->second.system;
}

void Pilot::think(Space& space) {
    if (space.current_order() != Order::None) return;
    const Sector& sector = space.sector();
    int goal = -1;
    if (same_name(sector.system, system_)) {
        goal = sector.find_base(base_);
    } else {
        const std::string gate = next_gate(install_, sector.system, system_);
        if (!gate.empty()) goal = sector.find(gate);
    }
    if (goal < 0) return;
    const LaneRoute route = quickest_route(sector, space.ship().position, goal);
    space.select(route.entry >= 0 ? route.entry : goal);
    space.order(Order::Dock);
}

}  // namespace fl
