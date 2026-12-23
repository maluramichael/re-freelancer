#include "game/cargo_bay.h"

#include <algorithm>
#include <utility>

namespace fl {
namespace {

constexpr double kClearance = 4;                 // s, JETTISON_CLEARANCE_TIME
constexpr float kPush = 10;                      // m/s, JETTISONED_CARGO_VELOCITY
constexpr float kLeast = 0.75f, kSpread = 0.5f;  // of it, by chance
constexpr char kThrown[] = "cargo_jettison";

}  // namespace

void CargoBay::set(Bay bay) {
    shut();
    bay_ = std::move(bay);
}

void CargoBay::shut() {
    waiting_.clear();
    door_ = {};
    open_ = false;
    clearance_ = 0;
}

void CargoBay::throw_out(const std::string& item, int count) {
    if (count > 0) waiting_.push_back({item, count});
}

void CargoBay::give_back(std::map<std::string, int>& cargo) const {
    for (const Drop& drop : waiting_) cargo[drop.item] += drop.count;
}

void CargoBay::sound(const std::string& nickname) {
    if (!nickname.empty()) sounds_.push_back(nickname);
}

std::vector<std::string> CargoBay::take_sounds() {
    return std::exchange(sounds_, {});
}

Crate CargoBay::step(const ShipState& ship) {
    clearance_ = std::max(0.0, clearance_ - kTick);
    const bool wanted = busy() || clearance_ > 0;
    if (wanted != open_) sound(wanted ? bay_.opens : bay_.closes);
    open_ = wanted;
    door_.step(open_, bay_.length, kTick, 0);

    Crate crate;
    crate.count = 0;
    if (!busy() || clearance_ > 0 || door_.at < bay_.length) return crate;
    crate.item = waiting_.front().item;
    crate.count = waiting_.front().count;
    waiting_.erase(waiting_.begin());
    crate.position = ship.position + transform_direction(ship.rotation, bay_.mouth);
    crate.velocity =
        ship.velocity + transform_direction(ship.rotation, bay_.way) * (kPush * (kLeast + kSpread * dice_.next()));
    clearance_ = kClearance;
    sound(kThrown);
    return crate;
}

}  // namespace fl
