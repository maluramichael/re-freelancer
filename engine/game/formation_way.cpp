#include "game/formation_way.h"

#include <algorithm>

#include "core/text.h"
#include "game/way_round.h"

namespace fl {
namespace {

constexpr float kNear = 200;     // so close to its place the ship holds it, as the original does
constexpr float kAhead = 3000;   // what lies further off is seen on the way
constexpr int kLook = 60;        // ticks between two looks, 1 s
constexpr int kLookAgain = 300;  // after a search that found nothing: it costs more than a look
constexpr float kTurnsAt = 25;   // so close to a point, else the ship cuts the corner into the wall
constexpr float kLeftIt = 500;   // a place that has moved this far needs a new way

}  // namespace

void FormationWay::forget() {
    way_.clear();
    wait_ = 0;
}

std::optional<Vec3> FormationWay::next(const Sector& sector, Vec3 ship, Vec3 place) {
    if (length(place - ship) <= kNear)
        forget();
    else if (--wait_ < 0)
        look(sector, ship, place);
    if (!way_.empty() && length(way_.back() - ship) < kTurnsAt) way_.pop_back();
    return way_.empty() ? std::nullopt : std::optional<Vec3>(way_.back());
}

void FormationWay::look(const Sector& sector, Vec3 ship, Vec3 place) {
    const auto ring = [&](int thing) {  // flown through
        return same_name(sector.things[static_cast<size_t>(thing)].type, "TRADELANE_RING");
    };
    wait_ = kLook;
    const Vec3 to = place - ship;
    if (way_is_free(sector, ship, ship + to * std::min(1.0f, kAhead / length(to)), ring)) {
        way_.clear();
        return;
    }
    if (!way_.empty() && length(place - planned_for_) < kLeftIt) {
        // The grid of the search leaves corners that need not be flown.
        while (way_.size() > 1 && way_is_free(sector, ship, way_[way_.size() - 2], ring)) way_.pop_back();
        return;
    }
    way_ = way_round(sector, ship, place, ring);
    std::reverse(way_.begin(), way_.end());
    planned_for_ = place;
    if (way_.empty()) wait_ = kLookAgain;
}

}  // namespace fl
