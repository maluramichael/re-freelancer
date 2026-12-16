#include "game/pilot.h"

#include <deque>
#include <map>
#include <stdexcept>

#include "data/universe.h"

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

struct Route {
    int first = -1;  // what to dock at
    double seconds = 0;
};

// The other end of the lane that starts at `ring`, and its length. -1 if `ring` is not an end.
int lane_end(const Sector& sector, int ring, float& distance) {
    const SystemObject* object = &sector.things[static_cast<size_t>(ring)].object;
    if (object->prev_ring.empty() == object->next_ring.empty()) return -1;
    const bool onwards = !object->next_ring.empty();
    distance = 0;
    int at = ring;
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const std::string& name = onwards ? object->next_ring : object->prev_ring;
        const int next = name.empty() ? -1 : sector.find(name);
        if (next < 0) break;
        const SystemObject& after = sector.things[static_cast<size_t>(next)].object;
        distance += length(after.position - object->position);
        object = &after;
        at = next;
    }
    return at;
}

// Straight to the goal, or first through a lane if that is faster.
Route plan(const Space& space, int goal) {
    const Sector& sector = space.sector();
    const Vec3 here = space.ship().position, there = sector.things[static_cast<size_t>(goal)].object.position;
    Route best{goal, length(there - here) / kCruiseSpeed};
    for (size_t i = 0; i < sector.things.size(); ++i) {
        float distance = 0;
        const int end = lane_end(sector, static_cast<int>(i), distance);
        if (end < 0) continue;
        const float to_entry = length(sector.things[i].object.position - here);
        const float from_exit = length(there - sector.things[static_cast<size_t>(end)].object.position);
        const double seconds = (to_entry + from_exit) / kCruiseSpeed + distance / kLaneSpeed + 20;
        if (seconds < best.seconds) best = {static_cast<int>(i), seconds};
    }
    return best;
}

}  // namespace

Pilot::Pilot(const Install& install, const std::string& base) : install_(install), base_(base) {
    for (const StarSystem& system : list_systems(install_)) {
        const StarSystem loaded = load_system(install_, system.nickname);
        for (const SystemObject& object : loaded.objects)
            if (same_name(object.dock_with, base)) {
                system_ = system.nickname;
                return;
            }
    }
    throw std::runtime_error("no way to dock at: " + base);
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
    space.select(plan(space, goal).first);
    space.order(Order::Dock);
}

}  // namespace fl
