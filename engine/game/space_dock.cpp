// The last seconds of a docking: the straight leg into the dock, level into the bay of a battleship, and on through a
// docking ring while the picture turns black.
#include <algorithm>
#include <cmath>

#include "game/space.h"

namespace fl {
namespace {

// Into a base its bars stand for the last 4 s before the landing, measured in footage: this far before the dock. At a
// ring 3 of the 4 are the flight through it.
constexpr float kBarsBefore = 120, kBarsBeforeRing = 25;
// Granted the dock, the original's ship flies on for 3 s (freelancer.exe 0x005dfb34), faster by 50 m/s every second up
// to 100 m/s (0x00542e10). The timer of the picture is 0.1 s ahead (0x0051ebd0) and its last second fades (0x0051eae0).
constexpr int kFlyOnTicks = 180;
constexpr float kFlyOnGains = 50, kFlyOnSpeed = 100;
constexpr float kFadeAhead = 0.1f, kFadeSeconds = 1;
constexpr float kRiseRate = 1.5f;  // how fast the rising ship takes up its speed, per second (assumed)

}  // namespace

bool Space::docking() const {
    if (order_ != Order::Dock || !final_) return false;
    if (fly_on_.under_way) return true;
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    return !to.object.dock_with.empty() &&
           length(to.mount - ship_.position) <
               to.mount_radius + kShipRadius + (to.flies_on ? kBarsBeforeRing : kBarsBefore);
}

float Space::darkness() const {
    if (!fly_on_.under_way) return 0;
    const float left = static_cast<float>(kFlyOnTicks - fly_on_.ticks) * kTick - kFadeAhead;
    return std::max(0.0f, std::min(1.0f, 1 - left / kFadeSeconds));
}

// Where the order to dock flies to: the start of the straight leg, then the mount.
Vec3 Space::dock_goal(const Thing& to) {
    // A lane ring is open to both sides.
    const bool behind =
        to.object.dock_with.empty() && to.object.goto_system.empty() && dot(ship_.position - to.mount, to.outward) < 0;
    const Vec3 start = to.mount + to.outward * (behind ? -kDockApproach : kDockApproach);
    // Once the ship has stood against something, a station is no longer entered from behind: the straight leg would
    // lead through it. Only then: flights that get through that way stay as they are.
    const bool behind_station = same_name(to.type, "STATION") && dot(ship_.position - to.mount, to.outward) <= 0;
    const bool close = length(to.mount - ship_.position) < kDockApproach * 0.8f && (tries_ == 0 || !behind_station);
    if (length(start - ship_.position) < 80 || close) final_ = true;
    return final_ ? to.mount : start;
}

bool Space::rising() const {
    return order_ == Order::Dock && final_ && !detouring_ && sector_.things[static_cast<size_t>(target_)].level;
}

// Into the bay of a battleship from below: the controls turn the ship level, it moves to the mount whatever its nose
// does, at the speed other docks are entered with. Seen in footage; how the original steers there is not read.
void Space::rise(const Controls& controls) {
    const Vec3 before = ship_.position, velocity = ship_.velocity;
    Controls level = controls;
    level.roll = std::max(-1.0f, std::min(1.0f, transform_direction(ship_.rotation, {1, 0, 0}).y * 2));
    fly(ship_, level, stats_);
    const Vec3 way = sector_.things[static_cast<size_t>(target_)].mount - before;
    const float share = std::max(0.15f, std::min(0.6f, length(way) / 300));
    const Vec3 wanted = normalize(way) * (share * stats_.thrust / stats_.drag);
    ship_.velocity = wanted + (velocity - wanted) * std::exp(-kRiseRate * kTick);
    ship_.position = before + ship_.velocity * kTick;
}

void Space::begin_fly_on(const Thing& to) {
    fly_on_ = {true, 0, length(ship_.velocity), to.outward * -1.0f};
}

void Space::fly_on() {
    ++fly_on_.ticks;
    const float gained = kFlyOnGains * static_cast<float>(fly_on_.ticks) * kTick;
    ship_.velocity = fly_on_.way * std::min(kFlyOnSpeed, fly_on_.entered_at + gained);
    ship_.position = ship_.position + ship_.velocity * kTick;
    if (fly_on_.ticks >= kFlyOnTicks) land();
}

void Space::land() {
    fly_on_ = {};
    permits_.maneuvers_locked = false;  // a lock holds the maneuver under way, which ends here
    const Thing& to = sector_.things[static_cast<size_t>(target_)];
    events_.push_back({SpaceEvent::Type::Docked, to.object.dock_with});
    order_ = Order::None;
    ship_.velocity = {};
    ship_.throttle = 0;
}

}  // namespace fl
