#include "game/space.h"
#include "game/field.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

// Cubes of rocks further from the ship than this cannot be touched.
constexpr float kRockReach = 600;

constexpr float kApproach = 500;     // where the straight leg into a dock begins
constexpr float kCruiseFrom = 2500;  // further away the cruise engine pays
constexpr float kCruiseUntil = 700;
constexpr float kExitSpeed = 80;

float unit(float value) {
    return std::max(-1.0f, std::min(1.0f, value));
}

// The rotation that points the nose along `direction`.
Mat4 heading(Vec3 direction) {
    const Vec3 nose = normalize(direction);
    const Vec3 up = std::fabs(nose.y) > 0.99f ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
    const Vec3 right = normalize(cross(nose, up));
    const Vec3 columns[3] = {right, cross(right, nose), nose * -1.0f};
    Mat4 rotation;
    for (int i = 0; i < 3; ++i) {
        rotation.m[0][i] = columns[i].x;
        rotation.m[1][i] = columns[i].y;
        rotation.m[2][i] = columns[i].z;
    }
    return rotation;
}

bool steers(const Controls& c) {
    return c.pitch != 0 || c.yaw != 0 || c.roll != 0 || c.strafe != 0 || c.throttle != 0 || c.reverse ||
           c.toggle_cruise || c.toggle_engine;
}

}  // namespace

Space::Space(Install install, const FlightStats& stats) : install_(std::move(install)), stats_(stats) {}

void Space::enter(const std::string& system) {
    sector_ = load_sector(install_, system);
    order_ = Order::None;
    target_ = leaving_ = ring_ = -1;
}

void Space::undock(int thing) {
    const Thing& from = sector_.things.at(static_cast<size_t>(thing));
    ship_ = ShipState();
    ship_.position = from.mount + from.outward * (kShipRadius * 3);
    ship_.rotation = heading(from.outward);
    ship_.velocity = from.outward * kExitSpeed;
    ship_.throttle = 0.5f;
    order_ = Order::None;
    leaving_ = thing;
}

void Space::select(int thing) {
    target_ = thing >= 0 && thing < static_cast<int>(sector_.things.size()) ? thing : -1;
    if (order_ != Order::Lane) order_ = Order::None;
}

void Space::select_next(int step) {
    std::vector<std::pair<float, int>> near;
    for (size_t i = 0; i < sector_.things.size(); ++i)
        if (sector_.things[i].object.name != 0)
            near.emplace_back(length(sector_.things[i].object.position - ship_.position), static_cast<int>(i));
    const int count = static_cast<int>(near.size());
    if (count <= 0) return;
    std::sort(near.begin(), near.end());
    int at = step > 0 ? -1 : 0;
    for (int i = 0; i < count; ++i)
        if (near[static_cast<size_t>(i)].second == target_) at = i;
    select(near[static_cast<size_t>(((at + step) % count + count) % count)].second);
}

void Space::order(Order order) {
    if (order_ == Order::Lane) return;  // a lane is left at its end
    if (target_ < 0 || (order == Order::Dock && !sector_.things[static_cast<size_t>(target_)].dockable))
        order = Order::None;
    order_ = order;
    final_ = false;
}

std::vector<SpaceEvent> Space::take_events() {
    std::vector<SpaceEvent> events;
    events.swap(events_);
    return events;
}

// One detour point beside the first planet or sun that is in the way.
Vec3 Space::around_obstacles(Vec3 goal) const {
    const Vec3 way = goal - ship_.position;
    const float far = length(way);
    if (far < 1) return goal;
    const Vec3 along = way * (1 / far);
    float first = far;
    Vec3 result = goal;
    for (const Thing& thing : sector_.things) {
        const bool sun = same_name(thing.type, "SUN");
        if (!sun && !same_name(thing.type, "PLANET")) continue;
        const float keep = std::max(thing.radius, thing.object.atmosphere) * 1.15f + 100;
        const float at = dot(thing.object.position - ship_.position, along);
        if (at <= 0 || at >= first) continue;
        const Vec3 closest = ship_.position + along * at;
        Vec3 aside = closest - thing.object.position;
        if (length(aside) >= keep || length(goal - thing.object.position) < keep) continue;
        aside = length(aside) > 1 ? normalize(aside) : Vec3{0, 1, 0};
        first = at;
        result = thing.object.position + aside * (keep * 1.2f);
    }
    return result;
}

Controls Space::steer() {
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    Vec3 goal = to.object.position;
    if (order_ == Order::Dock) {
        // A lane ring is open to both sides.
        const bool behind = to.object.dock_with.empty() && to.object.goto_system.empty() &&
                            dot(ship_.position - to.mount, to.outward) < 0;
        goal = to.mount + to.outward * (behind ? -kApproach : kApproach);
        if (length(goal - ship_.position) < 80 || length(to.mount - ship_.position) < kApproach * 0.8f) final_ = true;
        if (final_) goal = to.mount;
    }
    const Vec3 way = final_ ? goal - ship_.position : around_obstacles(goal) - ship_.position;
    const float distance = final_ ? length(way) : length(goal - ship_.position);
    const Vec3 nose = forward_of(ship_);
    const Vec3 right = transform_direction(ship_.rotation, {1, 0, 0}),
               top = transform_direction(ship_.rotation, {0, 1, 0});
    const float yaw = std::atan2(dot(way, right), dot(way, nose));
    const float pitch =
        std::atan2(dot(way, top), std::sqrt(std::pow(dot(way, right), 2.0f) + std::pow(dot(way, nose), 2.0f)));

    Controls controls;
    controls.yaw = unit(yaw * 2);
    controls.pitch = unit(pitch * 2);
    const bool aligned = std::fabs(yaw) < 0.15f && std::fabs(pitch) < 0.15f;
    const bool wants_cruise =
        !final_ && (ship_.cruise < 0 ? aligned && distance > kCruiseFrom : distance > kCruiseUntil);
    controls.toggle_cruise = wants_cruise != (ship_.cruise >= 0);
    if (!wants_cruise) {
        const float speed = aligned ? std::max(0.15f, std::min(final_ ? 0.6f : 1.0f, distance / 300)) : 0.0f;
        controls.throttle = unit((speed - ship_.throttle) * 10);
    }
    return controls;
}

void Space::collisions() {
    for (size_t i = 0; i < sector_.things.size(); ++i) {
        const Thing& thing = sector_.things[i];
        const int index = static_cast<int>(i);
        if (index == leaving_) {
            if (length(ship_.position - thing.object.position) > thing.radius + kShipRadius) leaving_ = -1;
            continue;
        }
        // On the last leg the dock lets the ship in; lane rings are flown through.
        if ((index == target_ && final_ && order_ == Order::Dock) || same_name(thing.type, "TRADELANE_RING")) continue;
        collide(thing, kShipRadius, ship_.position, ship_.velocity);
    }
    for (const PlacedRock& rock : rocks_near(sector_, ship_.position, kRockReach)) {
        if (length(ship_.position - rock.position) > rock.kind->thing.radius + kShipRadius) continue;
        Thing thing = rock.kind->thing;
        thing.object.position = rock.position;
        thing.world = rock.world;
        collide(thing, kShipRadius, ship_.position, ship_.velocity);
    }
}

void Space::arrive() {
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    if (order_ == Order::Goto) {
        if (length(to.object.position - ship_.position) < to.radius + 400) {
            order_ = Order::None;
            ship_.throttle = 0;
            ship_.cruise = -1;
        }
        return;
    }
    if (!final_ || length(to.mount - ship_.position) > to.mount_radius + kShipRadius) return;
    ship_.cruise = -1;
    if (!to.object.goto_system.empty()) {
        jump(SystemObject(to.object));
    } else if (!to.object.dock_with.empty()) {
        events_.push_back({SpaceEvent::Type::Docked, to.object.dock_with});
        order_ = Order::None;
        ship_.velocity = {};
        ship_.throttle = 0;
    } else {
        start_lane(target_);
    }
}

void Space::jump(const SystemObject& gate) {
    enter(gate.goto_system);
    const int exit = sector_.find(gate.goto_object);
    if (exit >= 0) undock(exit);
    events_.push_back({SpaceEvent::Type::Jumped, sector_.system});
}

int Space::ring_after(int ring, Way way) const {
    const SystemObject& object = sector_.things[static_cast<size_t>(ring)].object;
    const std::string& name = way == Way::Onwards ? object.next_ring : object.prev_ring;
    return name.empty() ? -1 : sector_.find(name);
}

void Space::start_lane(int ring) {
    const int next = ring_after(ring, Way::Onwards), previous = ring_after(ring, Way::Back);
    way_ = next >= 0 ? Way::Onwards : Way::Back;
    if (next >= 0 && previous >= 0) {
        // In the middle of a lane: the side the nose points to.
        const Vec3 to_next = sector_.things[static_cast<size_t>(next)].object.position - ship_.position;
        way_ = dot(to_next, forward_of(ship_)) >= 0 ? Way::Onwards : Way::Back;
    }
    ring_ = way_ == Way::Onwards ? next : previous;
    order_ = ring_ >= 0 ? Order::Lane : Order::None;
    if (order_ == Order::Lane)
        events_.push_back({SpaceEvent::Type::LaneEntered, sector_.things[static_cast<size_t>(ring)].object.nickname});
}

void Space::ride() {
    float step = kLaneSpeed * kTick;
    while (order_ == Order::Lane) {
        const Thing& ring = sector_.things[static_cast<size_t>(ring_)];
        const Vec3 way = ring.object.position - ship_.position;
        if (length(way) > step) {
            ship_.rotation = heading(way);
            ship_.position = ship_.position + normalize(way) * step;
            ship_.velocity = normalize(way) * kLaneSpeed;
            return;
        }
        step -= length(way);
        ship_.position = ring.object.position;
        const int next = ring_after(ring_, way_);
        if (next >= 0) {
            ring_ = next;
            continue;
        }
        order_ = Order::None;
        ship_.velocity = forward_of(ship_) * kExitSpeed;
        ship_.throttle = 0.5f;
        leaving_ = ring_;
        events_.push_back({SpaceEvent::Type::LaneLeft, ring.object.nickname});
    }
}

void Space::step(const Controls& player) {
    ++ticks_;
    if (order_ == Order::Lane) {
        ride();
        return;
    }
    if (order_ != Order::None && steers(player)) order_ = Order::None;
    const Controls controls = order_ == Order::None ? player : steer();
    fly(ship_, controls, stats_);
    collisions();
    if (order_ != Order::None) arrive();
}

}  // namespace fl
