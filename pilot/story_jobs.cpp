// Between two missions the story waits until the player is worth more: the pilot earns that with jobs from the board
// in the bar, as a player does (game/story.h, worth_before).
#include <cstdio>

#include "core/text.h"
#include "re/vk.h"
#include "story_pilot.h"

namespace fltest {
namespace {

constexpr int kTractor = 'B';
constexpr double kLongestWork = 20000;  // seconds of the game
constexpr int kMostJobs = 60;

// An ordered flight that runs into a hull or a rock stands still there: a player backs off and orders it again.
bool backs_off(Autopilot& pilot) {
    constexpr double kLook = 30;  // seconds between two looks at where the ship is
    const auto& ship = pilot.voyage.space().ship();
    const double since = pilot.time - pilot.looked_at;
    if (since < kLook) return false;
    // A longer gap means a fight or a base came in between: then this is only the first look.
    const bool stands = since < kLook + 1 && pilot.voyage.space().current_order() != fl::Order::None &&
                        fl::length(ship.position - pilot.was_at) < 100;
    pilot.looked_at = pilot.time;
    pilot.was_at = ship.position;
    if (!stands) return false;
    pilot.voyage.cancel();
    pilot.aside = ship.position + fl::transform_direction(ship.rotation, {0, 0.5f, 1}) * 3000.0f;
    pilot.aside_until = pilot.time + 15;
    return true;
}

// Docks at the base one stood on last, through the jump gates if it is elsewhere.
void go_home(Autopilot& pilot, const fl::Install& install) {
    const std::string& base = pilot.voyage.player().base;
    const std::string here = pilot.voyage.space().sector().system, home = base.substr(0, 4);
    if (!fl::same_name(here, home)) return pilot.order_to(gate_towards(install, here, home), re::kVkF3);
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int dock = sector.find_base(base);
    if (dock >= 0) pilot.order_to(sector.things[static_cast<size_t>(dock)].object.nickname, re::kVkF3);
}

bool brings_back(const Autopilot& pilot) {
    return pilot.voyage.job() && pilot.voyage.job()->phase() == fl::Job::Phase::Return;
}

// The easiest of the board; a fight against ships before one against platforms.
int easiest(const std::vector<fl::JobOffer>& offers) {
    int best = 0;
    const auto rank = [](const fl::JobOffer& offer) {
        return offer.difficulty + (offer.kind == fl::JobKind::Solars ? 1000 : 0);
    };
    for (size_t i = 1; i < offers.size(); ++i)
        if (rank(offers[i]) < rank(offers[static_cast<size_t>(best)])) best = static_cast<int>(i);
    return best;
}

// Takes the jobs of the board in the bar, flies them and brings the loot home.
void plan_jobs(Autopilot& plans, const fl::Install& install) {
    plans.talks = [](const Autopilot&) { return false; };
    plans.thrifty = true;
    plans.mend_below = 0.35f;
    plans.room = [](const Autopilot& self) {
        fl::Voyage& at = self.voyage;
        if (at.job()) return std::string();
        const bool empty = at.visit()->place() == "Bar" && (!at.board() || at.board()->offers().empty());
        return std::string(empty ? "" : "Bar");  // no offers: off and in again
    };
    plans.flees = brings_back;
    plans.flight = [&install](Autopilot& self) {
        if (backs_off(self)) return;
        const fl::Job* job = self.voyage.job();
        if (!job || job->phase() == fl::Job::Phase::Return) return go_home(self, install);
        self.order_to(fl::kWaypoint, re::kVkF2);
        if (job->phase() == fl::Job::Phase::Loot) self.voyage.press(kTractor);
    };
}

// After the last job: back to the base and stay in its room.
void plan_way_home(Autopilot& plans, const fl::Install& install) {
    plans.room = [](const Autopilot&) { return std::string("~"); };
    plans.flees = nullptr;
    plans.flight = [&install](Autopilot& self) {
        if (!backs_off(self)) go_home(self, install);
    };
}

// The easiest job of the board, when none is under way; true if it was taken. `number` counts the jobs taken.
bool take_a_job(Autopilot& pilot, int number) {
    fl::Voyage& voyage = pilot.voyage;
    fl::JobBoard* board = voyage.board();
    if (voyage.job() || !board || board->offers().empty()) return false;
    board->choose(easiest(board->offers()));
    voyage.press(re::kVkSpace);
    voyage.release(re::kVkSpace);
    if (!voyage.job()) return false;
    const fl::JobOffer& offer = voyage.job()->offer();
    std::printf("%7.1f job %d on %s: %d credits, difficulty %.3f, worth %d\n", pilot.time, number,
                voyage.docked().c_str(), offer.pay, offer.difficulty, voyage.worth());
    std::fflush(stdout);
    return true;
}

}  // namespace

bool earn_the_next(Autopilot& pilot, const fl::Install& install) {
    fl::Voyage& voyage = pilot.voyage;
    Autopilot before(voyage), plans(voyage);
    before.take_plans(pilot);  // given back at the end: the mission goes on with them
    plan_jobs(plans, install);
    pilot.take_plans(plans);
    const double start = pilot.time;
    const std::string home = voyage.docked();  // where the mission before ended, "" in space
    int taken = 0;
    std::printf("== jobs: worth %d, %d asked for\n", voyage.worth(), voyage.player().worth_due);
    while (!voyage.story() && pilot.time - start < kLongestWork && taken <= kMostJobs) {
        if (take_a_job(pilot, taken + 1)) ++taken;
        pilot.step();
    }
    // The last job may end out in space: the pilot goes back first, the plans of the next mission begin there.
    plan_way_home(plans, install);
    pilot.take_plans(plans);
    while (voyage.story() && !home.empty() && voyage.docked().empty() && pilot.time - start < kLongestWork)
        pilot.step();
    std::printf("== jobs done in %.0f s, %d taken, worth %d\n", pilot.time - start, taken, voyage.worth());
    pilot.take_plans(before);
    pilot.hands_off();
    return voyage.story() != nullptr;
}

}  // namespace fltest
