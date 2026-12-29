#include "game/space.h"
#include "game/field.h"

#include <algorithm>

#include "core/text.h"
#include "game/state_io.h"
#include "game/way_round.h"

namespace fl {
namespace {

// Cubes of rocks further from the ship than this cannot be touched.
constexpr float kRockReach = 600;

constexpr float kApproach = 500;  // where the straight leg into a dock begins
constexpr float kDoorFrom = 900;  // measured in footage of the original: a jump gate starts to open there
// The original holds its launch for launch_coast_time 0.5 s + launch_decel_time 2.5 s (common.dll 0x062b0270).
// A launched ship flies on rails (common.dll 0x062b0560): it brakes to 80 m/s and is let go 150 m before the mount.
constexpr float kLaunchBrakes = 2.5f, kLaunchCoasts = 0.5f;  // seconds
constexpr float kLaunchGoal = 150, kLaunchPush = 150;        // metres
// Into a base its bars stand for the last 4 s before the landing, measured in footage: this far before the dock.
constexpr float kBarsBefore = 120;
constexpr float kCruiseFrom = 2500;  // further away the cruise engine pays
constexpr float kCruiseUntil = 700;
// An order that has a ship standing against something for this long goes round it.
constexpr float kBudged = 20;    // a ship that has moved less than this is standing
constexpr int kPatience = 1200;  // ticks against it, 20 s: shorter stands end by themselves
constexpr float kRubbed = 100;   // to and fro within this far is no way on either
constexpr int kRubs = 3600;      // ticks against something meanwhile, 60 s
constexpr float kTurnsAt = 25;   // so close to a point of a way round, else the ship cuts the corner into the wall
constexpr float kAround = 300;   // how far off and aside
constexpr int kTries = 6;        // after that the order ends, the player has the ship back
constexpr int kWideAfter = 2;    // side steps that did not help: then the dock is approached from far out
constexpr float kWide = 1500;    // how far out on its axis, further for the largest stations

float unit(float value) {
    return std::max(-1.0f, std::min(1.0f, value));
}

bool steers(const Controls& c) {
    return c.pitch != 0 || c.yaw != 0 || c.roll != 0 || c.strafe != 0 || c.throttle != 0 || c.reverse ||
           c.toggle_cruise || c.toggle_engine;
}

}  // namespace

Space::Space(Install install, const FlightStats& stats) : install_(std::move(install)), stats_(stats) {}

void Space::io(Archive& a) {
    std::string system = sector_.system;
    a(system);
    if (a.loading() && !same_name(system, sector_.system)) enter(system);
    a(ship_, order_, target_, leaving_, final_, ride_, permits_, broken_);
    if (a.loading()) forget_obstacle();
    if (a.loading() && target_ >= static_cast<int>(sector_.things.size())) {  // a mission's dock: it is added anew
        target_ = -1;
        if (order_ != Order::Lane) order_ = Order::None;
    }
}

void Space::enter(const std::string& system) {
    sector_ = load_sector(install_, system);
    order_ = Order::None;
    target_ = leaving_ = -1;
    launch_ = {};
    forget_obstacle();
    ride_ = {};
    broken_.clear();
}

void Space::undock(int thing) {
    const Thing& from = sector_.things.at(static_cast<size_t>(thing));
    ship_ = ShipState();
    // A ship does not come out of an airlock into a wall (assumed): behind the one in the core of the lair there is
    // rock, so it comes out on the other side.
    Vec3 out = from.outward;
    if (same_name(from.type, "AIRLOCK_GATE")) {
        for (const Thing& wall : sector_.things) {
            Vec3 at = from.mount + from.outward * (kShipRadius * 3), still;
            if (&wall == &from || !collide(wall, kShipRadius, at, still)) continue;
            out = from.outward * -1.0f;
            break;
        }
    }
    ship_.position = from.mount + out * (kShipRadius * 3);
    ship_.rotation = heading(out);
    ship_.velocity = out * kExitSpeed;
    ship_.throttle = 0.5f;
    order_ = Order::None;
    leaving_ = thing;
}

void Space::launch(int thing) {
    undock(thing);
    const Thing& from = sector_.things.at(static_cast<size_t>(thing));
    // An airlock lets ships out on the side undock() found.
    const Vec3 way = same_name(from.type, "AIRLOCK_GATE") ? forward_of(ship_) : from.launch_way;
    launch_ = {time() + kLaunchBrakes + kLaunchCoasts, from.launch_mount + way * kLaunchGoal, way, from.launch_camera};
    ship_.rotation = heading(way);
    ship_.throttle = 1;
    slide_out();
}

void Space::slide_out() {
    const float left = std::max(0.0f, static_cast<float>(launch_.ends - time()));
    const float braking = std::max(0.0f, left - kLaunchCoasts) / kLaunchBrakes;
    const float back = kExitSpeed * left + kLaunchPush * braking * braking;
    ship_.position = launch_.goal - launch_.way * back;
    ship_.velocity = launch_.way * (kExitSpeed + 2 * kLaunchPush * braking / kLaunchBrakes);
}

bool Space::docking() const {
    if (order_ != Order::Dock || !final_) return false;
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    return !to.object.dock_with.empty() &&
           length(to.mount - ship_.position) < to.mount_radius + kShipRadius + kBarsBefore;
}

std::optional<Vec3> Space::port_camera() const {
    if (launching()) return launch_.camera;
    if (docking()) return sector_.things[static_cast<size_t>(target_)].dock_camera;
    return std::nullopt;
}

bool Space::lets_through(int thing) const {
    if (thing < 0) return false;
    if (thing == leaving_) return true;
    if (thing != target_ || order_ != Order::Dock) return false;
    return length(sector_.things[static_cast<size_t>(thing)].mount - ship_.position) < kDoorFrom;
}

void Space::add_dock(const SystemObject& object) {
    if (sector_.find_base(object.dock_with) < 0) fl::add_dock(sector_, install_, object);
}

void Space::select(int thing) {
    if (docking()) return;
    target_ = thing >= 0 && thing < static_cast<int>(sector_.things.size()) ? thing : -1;
    if (order_ != Order::Lane) order_ = Order::None;
}

void Space::select_next(int step) {
    std::vector<std::pair<float, int>> by_distance;
    for (size_t i = 0; i < sector_.things.size(); ++i)
        if (sector_.things[i].object.name != 0 || sector_.things[i].added)
            by_distance.emplace_back(length(sector_.things[i].object.position - ship_.position), static_cast<int>(i));
    const int count = static_cast<int>(by_distance.size());
    if (count <= 0) return;
    std::sort(by_distance.begin(), by_distance.end());
    int at = step > 0 ? -1 : 0;
    for (int i = 0; i < count; ++i)
        if (by_distance[static_cast<size_t>(i)].second == target_) at = i;
    select(by_distance[static_cast<size_t>(((at + step) % count + count) % count)].second);
}

// The rock a station stands on (Ku07_02_Asteroid) leads into the same base but has no docking point of its own.
int Space::door_of(int thing) const {
    const Thing& part = sector_.things[static_cast<size_t>(thing)];
    const int station = part.mount_radius > 0 || part.object.parent.empty() ? -1 : sector_.find(part.object.parent);
    if (station < 0) return thing;
    const Thing& whole = sector_.things[static_cast<size_t>(station)];
    return whole.dockable && same_name(whole.object.dock_with, part.object.dock_with) ? station : thing;
}

void Space::order(Order order) {
    if (order_ == Order::Lane || permits_.maneuvers_locked || docking()) return;  // a lane is left at its end
    if (target_ < 0) order = Order::None;
    if (order == Order::Dock) {
        target_ = door_of(target_);
        const Thing& thing = sector_.things[static_cast<size_t>(target_)];
        const bool dock = !thing.object.dock_with.empty() || !thing.object.goto_system.empty();
        const bool allowed = permits_.dock_maneuver && (!dock || permits_.may_dock(thing.object.nickname));
        if (!thing.dockable || !allowed) order = Order::None;
    }
    order_ = order;
    final_ = false;
    forget_obstacle();
    if (order != Order::None) events_.push_back({SpaceEvent::Type::Ordered, nickname(target_), "", order});
}

// ponytail: no model, no collision; the side to come from is where the ship is now.
void Space::add_dock(const std::string& nickname, const std::string& base, Vec3 position) {
    if (sector_.find(nickname) >= 0) return;
    constexpr float kRadius = 150;
    SystemObject object;
    object.nickname = nickname;
    object.position = position;
    object.dock_with = base;
    const Vec3 side = ship_.position - position;
    Thing thing{object,
                "DOCKING_RING",
                translation(position),
                kRadius,
                nullptr,
                true,
                position,
                length(side) > 1 ? normalize(side) : Vec3{0, 0, 1},
                kRadius,
                true};
    thing.launch_mount = thing.mount;
    thing.launch_way = thing.outward;
    sector_.things.push_back(std::move(thing));
}

void Space::put(const ShipState& ship) {
    hold();
    launch_ = {};
    ship_ = ship;
}

void Space::set_waypoint(Vec3 position) {
    const int found = sector_.find(kWaypoint);
    if (found >= 0) {
        sector_.things[static_cast<size_t>(found)].object.position = position;
        return;
    }
    SystemObject object;
    object.nickname = kWaypoint;
    object.position = position;
    Thing thing{object, kWaypoint, translation(position), 0, nullptr, false, position, {0, 0, 1}, 0, true};
    sector_.things.push_back(std::move(thing));
    if (target_ < 0) target_ = static_cast<int>(sector_.things.size()) - 1;
}

void Space::clear_waypoint() {
    const int found = sector_.find(kWaypoint);
    if (found < 0) return;
    if (target_ == found) select(-1);
    if (target_ > found) --target_;
    if (leaving_ > found) --leaving_;
    sector_.things.erase(sector_.things.begin() + found);
    forget_obstacle();
}

void Space::hold() {
    if (order_ != Order::Lane) order_ = Order::None;
    ship_.throttle = 0;
    ship_.cruise = -1;
}

bool Space::join(const LaneRide& ride) {
    if (order_ == Order::Lane || ride.ring < 0 || ride.from < 0) return false;
    ride_ = ride;
    order_ = Order::Lane;
    events_.push_back({SpaceEvent::Type::LaneEntered, nickname(ride.from), nickname(ride.ring)});
    return true;
}

std::vector<SpaceEvent> Space::take_events() {
    std::vector<SpaceEvent> events;
    events.swap(events_);
    return events;
}

// One detour point beside the first thing in the way: a planet, sun or station, or what has stopped the order.
Vec3 Space::around_obstacles(Vec3 goal) const {
    const Vec3 way = goal - ship_.position;
    const float distance = length(way);
    if (distance < 1) return goal;
    const Vec3 along = way * (1 / distance);
    float first = distance;
    Vec3 result = goal;
    for (const Thing& thing : sector_.things) {
        const bool sun = same_name(thing.type, "SUN");
        const bool stopped = (stopped_by_ >= 0 && &thing == &sector_.things[static_cast<size_t>(stopped_by_)]) ||
                             (wide_ && &thing == &sector_.things[static_cast<size_t>(target_)]);
        if (!stopped && !sun && !same_name(thing.type, "PLANET") && !same_name(thing.type, "STATION")) continue;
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

void Space::forget_obstacle() {
    detouring_ = wide_ = false;
    way_.clear();
    stopped_by_ = -1;
    stood_ = rubbed_ = tries_ = 0;
}

// Finds a way through everything solid to the start of the last leg. false if there is none.
bool Space::plan_way() {
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    const auto ring = [&](int thing) {
        return same_name(sector_.things[static_cast<size_t>(thing)].type, "TRADELANE_RING");
    };
    way_ = way_round(sector_, ship_.position, to.mount + to.outward * kApproach, ring);
    // An airlock joins two places that are closed to each other, the ship may be in the one behind it.
    if (way_.empty() && same_name(to.type, "AIRLOCK_GATE"))
        way_ = way_round(sector_, ship_.position, to.mount - to.outward * kApproach, ring);
    if (way_.empty()) return false;
    std::reverse(way_.begin(), way_.end());
    detour_ = way_.back();
    way_.pop_back();
    detouring_ = true;
    final_ = wide_ = false;
    return true;
}

// The original pushes its ships sideways past whatever is in the way (CNudgeEngine). Ours flies off what has stopped it
// and to the side the goal is on, then takes up its way again; stopped once more, it tries the other sides.
void Space::go_around(const Contact& contact) {
    if (tries_ >= kTries && !permits_.maneuvers_locked) {
        hold();
        return;
    }
    if (contact.thing != target_) stopped_by_ = contact.thing;
    way_.clear();
    // Only after a side step that did not help: it is enough at most docks, and flights with it stay as they are.
    if (order_ == Order::Dock && contact.thing >= 0 && tries_ > 0 && plan_way()) {
        ++tries_;
        return;
    }
    const Vec3 off = contact.off;
    const Vec3 to = sector_.things[static_cast<size_t>(target_)].object.position - ship_.position;
    Vec3 aside = to - off * dot(to, off);
    // Dead ahead there is no side: up, or north of what is flown against from above.
    if (length(aside) < length(to) * 0.2f) {
        const Vec3 up = std::fabs(off.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{0, 0, 1};
        aside = up - off * dot(up, off);
    }
    aside = normalize(aside);
    if (tries_ % 2 == 1) aside = cross(off, aside);
    if (tries_ % 4 >= 2) aside = aside * -1.0f;
    ++tries_;
    wide_ = order_ == Order::Dock && tries_ > kWideAfter;
    detour_ = ship_.position + (off + aside) * kAround;
    detouring_ = true;
    final_ = false;
}

// Where the order to dock flies to: the start of the straight leg, then the mount.
Vec3 Space::dock_goal(const Thing& to) {
    // A lane ring is open to both sides.
    const bool behind =
        to.object.dock_with.empty() && to.object.goto_system.empty() && dot(ship_.position - to.mount, to.outward) < 0;
    const Vec3 start = to.mount + to.outward * (behind ? -kApproach : kApproach);
    // Once the ship has stood against something, a station is no longer entered from behind: the straight leg would
    // lead through it. Only then: flights that get through that way stay as they are.
    const bool behind_station = same_name(to.type, "STATION") && dot(ship_.position - to.mount, to.outward) <= 0;
    const bool close = length(to.mount - ship_.position) < kApproach * 0.8f && (tries_ == 0 || !behind_station);
    if (length(start - ship_.position) < 80 || close) final_ = true;
    return final_ ? to.mount : start;
}

Controls Space::steer() {
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    Vec3 goal = to.object.position;
    if (detouring_ && length(detour_ - ship_.position) < (way_.empty() ? 80 : kTurnsAt)) {
        detouring_ = !way_.empty();
        if (detouring_) {
            detour_ = way_.back();
            way_.pop_back();
        }
    }
    if (detouring_) {
        goal = detour_;
    } else if (wide_) {
        goal = to.mount + to.outward * std::max(kWide, to.radius * 1.15f + 300);
        wide_ = length(goal - ship_.position) > 150;
    } else if (order_ == Order::Dock) {
        goal = dock_goal(to);
    }
    const bool straight = final_ || detouring_;
    const Vec3 way = straight ? goal - ship_.position : around_obstacles(goal) - ship_.position;
    const float distance = straight ? length(way) : length(goal - ship_.position);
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

// The parts of a station lie across some berths (Ku03_04, Hi02_02): they let a ship in and out with it.
bool Space::belongs_to(int thing, int dock) const {
    const auto object = [&](int index) -> const SystemObject& {
        return sector_.things[static_cast<size_t>(index)].object;
    };
    return thing == dock || same_name(object(thing).parent, object(dock).nickname);
}

Space::Contact Space::collisions() {
    Contact contact;
    bool inside = false;  // still between the walls of the dock it comes from
    const auto hit = [&](const Thing& thing, int index) {
        const Vec3 before = ship_.position;
        if (!collide(thing, kShipRadius, ship_.position, ship_.velocity)) return;
        const Vec3 off = ship_.position - before;
        if (length(off) > 0) contact = {normalize(off), index, true};
    };
    for (size_t i = 0; i < sector_.things.size(); ++i) {
        const Thing& thing = sector_.things[i];
        const int index = static_cast<int>(i);
        if (leaving_ >= 0 && belongs_to(index, leaving_)) {
            if (length(ship_.position - thing.object.position) <= thing.radius + kShipRadius) inside = true;
            continue;
        }
        // On the last leg the dock lets the ship in; lane rings are flown through.
        if (final_ && order_ == Order::Dock && belongs_to(index, target_)) continue;
        if (same_name(thing.type, "TRADELANE_RING")) continue;
        hit(thing, index);
    }
    if (!inside) leaving_ = -1;
    for (const PlacedRock& rock : rocks_near(sector_, ship_.position, kRockReach)) {
        if (length(ship_.position - rock.position) > rock.kind->thing.radius + kShipRadius) continue;
        Thing thing = rock.kind->thing;
        thing.object.position = rock.position;
        thing.world = rock.world;
        hit(thing, -1);
    }
    return contact;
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
        permits_.maneuvers_locked = false;  // a lock holds the maneuver under way, which ends here
        events_.push_back({SpaceEvent::Type::Docked, to.object.dock_with});
        order_ = Order::None;
        ship_.velocity = {};
        ship_.throttle = 0;
    } else {
        start_lane(target_);
    }
}

void Space::jump(const SystemObject& gate) {
    const std::string left = sector_.system;
    last_gate_ = gate;
    enter(gate.goto_system);
    const int exit = sector_.find(gate.goto_object);
    if (exit >= 0) undock(exit);
    events_.push_back({SpaceEvent::Type::Jumped, sector_.system, left});
}

// ponytail: the two rings of a permit are where one gets on and a ring further along the lane (the next or the end of
// the stretch); the ride has to lead there when that is all that is allowed.
bool Space::ride_ends_at(const LaneRide& ride) const {
    if (permits_.lane || permits_.lane_except.size() < 2) return true;
    if (sector_.find(permits_.lane_except[1]) < 0) return true;  // M10 names a ring Rh04 does not have
    int at = ride.ring;
    for (int i = 0; i < 200 && at >= 0; ++i) {
        if (same_name(nickname(at), permits_.lane_except[1])) return true;
        at = ring_after(sector_, at, ride.way);
    }
    return false;
}

void Space::start_lane(int ring) {
    LaneRide ride;
    if (!board_lane(sector_, ring, ship_, ride) || broken_.count(lower(nickname(ride.ring))) ||
        !permits_.may_board_at(nickname(ring)) || !ride_ends_at(ride)) {
        order_ = Order::None;
        return;
    }
    order_ = Order::None;
    join(ride);
}

void Space::go_on() {
    const LaneStep step = ride_lane(sector_, broken_, ride_, ship_);
    for (size_t i = 0; i < step.passed.size(); ++i) {
        const int ring = step.passed[i];
        if (step.left && i + 1 == step.passed.size()) {
            order_ = Order::None;
            leaving_ = ring;
            events_.push_back({SpaceEvent::Type::LaneLeft, nickname(ring), nickname(ride_.from)});
        } else {
            const int next = ring_after(sector_, ring, ride_.way);
            events_.push_back({SpaceEvent::Type::LanePassed, nickname(ring), nickname(next)});
        }
    }
}

void Space::step(const Controls& player) {
    ++ticks_;
    if (order_ == Order::Lane) {
        go_on();
        return;
    }
    if (launch_.ends > 0) {  // an order given meanwhile begins afterwards
        slide_out();
        if (!launching()) launch_ = {};
        return;
    }
    if (order_ != Order::None && steers(player) && !permits_.maneuvers_locked && !docking()) order_ = Order::None;
    const Controls controls = order_ == Order::None ? player : steer();
    fly(ship_, controls, stats_);
    const Contact contact = collisions();
    if (order_ == Order::None) return;
    // Turning on the spot does not touch: only moving on starts the patience anew, sliding along a thing included.
    const auto stands = [&](Vec3& at, int& ticks, float budged, int patience) {
        if (length(ship_.position - at) >= budged) {
            at = ship_.position;
            ticks = 0;
        } else if (contact.touched) {
            ++ticks;
        }
        return ticks >= patience;
    };
    const bool stood = stands(stood_at_, stood_, kBudged, kPatience);
    if (stands(rubbed_at_, rubbed_, kRubbed, kRubs) || stood) {
        stood_ = rubbed_ = 0;
        go_around(contact);
        if (order_ == Order::None) return;
    }
    arrive();
}

}  // namespace fl
