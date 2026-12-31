#include "game/lane.h"

#include "core/text.h"

namespace fl {
namespace {

bool open(const Sector& sector, const BrokenRings& broken, int ring) {
    return ring >= 0 && broken.count(lower(sector.things[static_cast<size_t>(ring)].object.nickname)) == 0;
}

}  // namespace

int ring_after(const Sector& sector, int ring, Way way) {
    const SystemObject& object = sector.things[static_cast<size_t>(ring)].object;
    const std::string& name = way == Way::Onwards ? object.next_ring : object.prev_ring;
    return name.empty() ? -1 : sector.find(name);
}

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

LaneRoute quickest_route(const Sector& sector, Vec3 from, int goal) {
    const Vec3 there = sector.things[static_cast<size_t>(goal)].object.position;
    LaneRoute best{-1, -1, length(there - from) / kCruiseSpeed};
    for (size_t i = 0; i < sector.things.size(); ++i) {
        float distance = 0;
        const int end = lane_end(sector, static_cast<int>(i), distance);
        if (end < 0) continue;
        const float to_entry = length(sector.things[i].object.position - from);
        const float from_exit = length(there - sector.things[static_cast<size_t>(end)].object.position);
        const double seconds = (to_entry + from_exit) / kCruiseSpeed + distance / kLaneSpeed + 20;
        if (seconds < best.seconds) best = {static_cast<int>(i), end, seconds};
    }
    return best;
}

bool board_lane(const Sector& sector, int ring, const ShipState& ship, LaneRide& ride) {
    const int next = ring_after(sector, ring, Way::Onwards), previous = ring_after(sector, ring, Way::Back);
    Way way = next >= 0 ? Way::Onwards : Way::Back;
    if (next >= 0 && previous >= 0) {
        // In the middle of a lane: the side the nose points to.
        const Vec3 to_next = sector.things[static_cast<size_t>(next)].object.position - ship.position;
        way = dot(to_next, forward_of(ship)) >= 0 ? Way::Onwards : Way::Back;
    }
    const int first = way == Way::Onwards ? next : previous;
    if (first < 0) return false;
    ride = {first, ring, way};
    return true;
}

LaneStep ride_lane(const Sector& sector, const BrokenRings& broken, LaneRide& ride, ShipState& ship) {
    LaneStep done;
    float step = kLaneSpeed * kTick;
    while (!done.left) {
        const Thing& ring = sector.things[static_cast<size_t>(ride.ring)];
        const Vec3 way = ring.object.position - ship.position;
        if (length(way) > step) {
            ship.rotation = heading(way);
            ship.position = ship.position + normalize(way) * step;
            ship.velocity = normalize(way) * kLaneSpeed;
            break;
        }
        step -= length(way);
        ship.position = ring.object.position;
        done.passed.push_back(ride.ring);
        const int next = ring_after(sector, ride.ring, ride.way);
        if (open(sector, broken, next)) {
            ride.ring = next;
            continue;
        }
        ship.velocity = forward_of(ship) * kExitSpeed;
        ship.throttle = 0.5f;
        done.left = true;
    }
    return done;
}

}  // namespace fl
