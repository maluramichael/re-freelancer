#include "siege_m12.h"

#include <algorithm>
#include <string>

namespace fltest {

namespace {

constexpr fl::Vec3 kMiddle{-1377, 0, -1234};  // of the lair

int enemies_within(const Autopilot& pilot, const fl::Vec3& place, float reach) {
    const fl::Battle& battle = pilot.voyage.skirmish().battle();
    int count = 0;
    for (const auto& entry : battle.fighters())
        count += entry.second.alive && entry.second.spec.type != "solar" &&
                 battle.hostile(pilot.voyage.skirmish().player(), entry.first) &&
                 fl::length(entry.second.ship.position - place) < reach;
    return count;
}

}  // namespace

int enemies_around(const Autopilot& pilot, const fl::Vec3& place) {
    return enemies_within(pilot, place, 1500);
}

void Siege::begin(const Autopilot& pilot) {
    const int first = first_ < 0 ? pilot.voyage.losses() : first_;
    *this = {};
    first_ = first;
    losses_ = pilot.voyage.losses();
    begun_ = pilot.time;
}

bool Siege::flies(Autopilot& pilot, const fl::Fighter& generator) {
    const fl::Fighter* own = pilot.voyage.skirmish().battle().find(pilot.voyage.skirmish().player());
    if (!own) return false;
    if (losses_ != pilot.voyage.losses()) begin(pilot);
    if (keeps_away(pilot, *own, generator)) {
        pass_above(pilot, generator);
        return true;
    }
    if (!shakes_off(pilot, *own)) return false;
    pilot.voyage.skirmish().hunt(true);
    return true;
}

bool Siege::keeps_away(const Autopilot& pilot, const fl::Fighter& own, const fl::Fighter& generator) {
    constexpr double kRecharge = 45;
    constexpr int kWing = 4;
    // A player who has lost the ship here three times tries differently.
    const int tries = pilot.voyage.losses() - first_;
    const double later = tries > 2 ? 20.0 * ((tries - 2) % 5) : 0;
    const double lasts = pilot.time - begun_ - later;
    if (lasts < 50) return true;
    // While half the shield still stands: the way out of the crowd takes a few seconds under its fire. Not in the last
    // three seconds of a generator.
    const bool nearly_done = going_for_ == &generator && generator.hull < 9000;
    if (!out_ && !nearly_done && own.shield < own.spec.shield.capacity * 0.5f) {
        out_ = true;
        out_since_ = pilot.time;
    }
    if (own.shield >= own.spec.shield.capacity * 0.95f || pilot.time - out_since_ > kRecharge) out_ = false;
    if (out_) {
        going_for_ = nullptr;
        return true;
    }
    if (going_for_ == &generator) return false;
    // the longer it takes, the more of them it puts up with: the clock kills as well
    const int most = kWing + static_cast<int>(std::max(0.0, lasts - 150) / 80);
    const int crowd =
        std::max(enemies_around(pilot, generator.ship.position), enemies_around(pilot, own.ship.position));
    if (lasts < 290 && crowd > most) return true;
    going_for_ = &generator;
    return false;
}

// Two or three who have followed the ship empty its shield while it shoots at the generator, and none of them lasts two
// seconds under its guns.
bool Siege::shakes_off(const Autopilot& pilot, const fl::Fighter& own) {
    const int close = enemies_within(pilot, own.ship.position, 1000);
    if (close == 0 || close > 4)
        shaking_off_ = false;
    else if (own.shield < own.spec.shield.capacity * 0.7f)
        shaking_off_ = true;
    return shaking_off_;
}

void Siege::pass_above(Autopilot& pilot, const fl::Fighter& generator) {
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const fl::Vec3 above = generator.ship.position + fl::Vec3{0, 1200, 0};
    // turns while the cruise engine still runs: it ends 900 m before the point
    if (fl::length(turn_ - at) < 1100 || fl::length(turn_ - above) > 4000)
        turn_ = above + fl::normalize({above.x - at.x, 0, above.z - at.z}) * 3000;
    // beside the walls of the lair first outwards and up, or the ship gets stuck on them
    const fl::Vec3 outwards = fl::normalize({at.x - kMiddle.x, 0, at.z - kMiddle.z});
    pilot.fly_to_point(at.y < 600 ? at + outwards * 3000 + fl::Vec3{0, 2000, 0} : turn_, 100);
    // the cruise engine takes five seconds to start: not standing still
    pilot.voyage.press('W');
    pilot.voyage.press(static_cast<int>(pilot.time / 2) % 2 ? 'A' : 'D');
}

bool Siege::too_late(const Autopilot& pilot) const {
    const std::string& objective = pilot.story().objective();
    return losses_ == pilot.voyage.losses() && pilot.time - begun_ > 385 &&
           (objective == "mlog_destroy_the_shield" || objective == "mlog_above_the_airlock" ||
            objective == "mlog_goto_the_airlock");
}

}  // namespace fltest
