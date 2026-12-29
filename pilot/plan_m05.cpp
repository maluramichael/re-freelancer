// The story pilot's plans for M05 to M07.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/mission.h"
#include "game/voyage.h"
#include "re/vk.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using fltest::gate_towards;

// Flies where the objective says: to a thing of the system (a ring, a gate, a base), through the gates to another
// system, to a ship or a marker.
// What the pilot carries from one step to the next. The calls on the way ("keep going") change the objective to one
// without a place: the last place stays the goal.
struct Course {
    fl::Vec3 goal;
    // The ring that is being flown through: the point beyond it, until when the way through goes on whatever the
    // objective says (it counts a ring as passed before the ship is through it).
    struct Carry {
        std::string objective;
        fl::Vec3 point;
        double until = 0;
    } carry;
    size_t rival = 0;  // how many rings of the race the rival is through
    std::string ring;  // the one the player flies to, and since when
    double ring_since = 0;
};

// The ring race of M06: the objectives mlog_3 to mlog_21 are its rings. Nothing is shot at: the platforms and the
// rival are friends at first, and whoever stops for them when they open fire near the end loses the race.
bool racing(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    if (pilot.story().name() != "M06" || objective.rfind("mlog_", 0) != 0) return false;
    const int number = std::atoi(objective.c_str() + 5);
    return number >= 3 && number <= 21;
}

// The ambush of M06 has begun: its ships drop their cloak and go for whoever is nearest, and that is the player.
bool ambushed(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    if (pilot.story().name() != "M06" || !pilot.story().fleet().fighter("q_escort3")) return false;
    if (objective == "nn_protectq" || objective == "nn_gunship" || objective == "nn_killallTLambush") return true;
    return objective.empty() && pilot.story().fleet().fighter("TL_h_gunship");  // not shown for a moment
}

// Out of their fire and round behind the escort, which cannot be killed and is then the nearest.
bool behind_the_escort(Autopilot& pilot) {
    constexpr float kBehind = 1500;
    if (!ambushed(pilot)) return false;
    const fl::Vec3 guard = pilot.story().fleet().fighter("q_escort3")->ship.position;
    const int enemy = pilot.voyage.skirmish().battle().nearest_enemy(pilot.voyage.skirmish().player());
    const fl::Fighter* nearby = pilot.voyage.skirmish().battle().find(enemy);
    const fl::Vec3 from = nearby ? nearby->ship.position : pilot.voyage.space().ship().position;
    pilot.fly_to_point(guard + fl::normalize(guard - from) * kBehind, 300);
    return true;
}

// M05 at Baxter Station in the ship of a new game (1100 hull; the whole run has the Defender with 1600 by then): the
// gunboat among the Rheinland ships first, then the fighters, as the guides say (docs/loesungsweg.md). Left to the
// nearest enemy, the small ship is lost again and again.
bool at_the_depot(const Autopilot& pilot) {
    const fl::Fighter* own = pilot.voyage.skirmish().battle().find(pilot.voyage.skirmish().player());
    return pilot.story().name() == "M05" && pilot.story().objective() == "mlog_22860" && own && own->spec.hull < 1500;
}

bool sinks_the_gunboat(Autopilot& pilot) {
    if (!at_the_depot(pilot)) return false;
    const fl::Fighter* boat = pilot.story().fleet().fighter("rg_enc3_1");
    pilot.voyage.release(fltest::kRightButton);
    if (boat && boat->alive) {
        pilot.attack_run(*boat);
    } else {
        pilot.voyage.skirmish().hunt(true);
        pilot.break_the_circle();
    }
    return true;
}

// The fights that are not for the player's ship (its guns do not hurt heavy fighters before it is shot to pieces):
// the friends that cannot be killed do them, the player stays out of it.
// The battleship in the fleet of M07, while the player is in reach of its turrets. The Order brings it down in about a
// minute, and the guides say to stay away from the big ships (docs/loesungsweg.md).
const fl::Fighter* battleship_of_the_fleet(const Autopilot& pilot) {
    constexpr float kReach = 1800;
    if (pilot.story().name() != "M07") return nullptr;
    const fl::Fighter* ship = pilot.story().fleet().fighter("sluthammer1");
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const bool there = ship && ship->alive && ship->cloak < 1;
    return there && fl::length(ship->ship.position - at) < kReach ? ship : nullptr;
}

// Tau-23: fighters wait at the lane. Without a single shield battery left the friends have to clear it.
bool drained_at_tau23(const Autopilot& pilot) {
    if (pilot.story().objective() != "mlog_take_the_tradelane_to_the_tau23_gate") return false;
    const fl::Fighter* own = pilot.voyage.skirmish().battle().find(pilot.voyage.skirmish().player());
    return own && own->batteries == 0;
}

bool fleeing(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    // the depot: not left to the combat autopilot (sinks_the_gunboat)
    if (ambushed(pilot) || battleship_of_the_fleet(pilot) || at_the_depot(pilot)) return true;
    return objective == "mlog_22835" || objective == "mlog_22850" || objective == "mlog_22910" ||
           objective == "mlog_22880" || objective == "nn_gonav1" || objective == "nn_killhostiles" ||
           // Tau-31: a battleship with gunboats waits at the lane, everybody runs for the broken one
           objective == "mlog_take_the_tradelane_to_the_tau29_gate" || objective == "mlog_fly_to_the_tradelane" ||
           // the friends wait there, the two gunboats at the broken lane may live
           objective == "mlog_meet_up_with_the_others_at_the_tau29_hole" ||
           objective == "mlog_take_the_jumphole_to_tau29" ||
           // the rival cheats once the player leads: then his friends are shot at like anybody else
           racing(pilot) || drained_at_tau23(pilot);
}

// While the friends fight: stay with them. Later the way leads on.
bool stay_with_friend(Autopilot& pilot) {
    const fl::Fighter* guard = pilot.story().fleet().fighter("q_escort3");
    if (pilot.story().objective() == "nn_killhostiles" && guard) {
        // they wait until someone comes close (assumed, see waits()): lead the guard up to them, then stay with it
        const fl::Fighter* enemy = pilot.story().fleet().fighter("holeboy1");
        const bool distant = enemy && fl::length(enemy->ship.position - guard->ship.position) > 2300;
        pilot.fly_to_point(distant ? enemy->ship.position : guard->ship.position, distant ? 2000.0f : 600.0f);
        return true;
    }
    const fl::Fighter* juni = pilot.story().fleet().fighter("juni");
    if (pilot.story().name() != "M05" || !fleeing(pilot) || pilot.story().objective() == "mlog_22850" || !juni)
        return false;
    pilot.fly_to_point(juni->ship.position, 600);
    return true;
}

// A thing of the sector the order "dock" takes: a lane ring, or a dock one may dock at (not yet: fly there by hand).
bool may_take(const Autopilot& pilot, const std::string& nickname) {
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int found = sector.find(nickname);
    if (found < 0) return false;
    return fl::same_name(sector.things[static_cast<size_t>(found)].type, "TRADELANE_RING") ||
           pilot.voyage.space().permits().may_dock(nickname);
}

constexpr float kRing = 50;  // flown through a ring of a race: well inside what the mission counts as passed

// A ring is flown through along its axis (assumed: the z axis of the model): first to a point in front of it on the
// side the ship is on, then through.
fl::Vec3 ring_goal(fl::Vec3 own, const fl::Thing& ring, bool& through) {
    constexpr float kFront = 300, kThrough = 250, kOnAxis = 60;
    const fl::Vec3 axis = fl::normalize(fl::transform_direction(ring.world, {0, 0, 1}));
    const fl::Vec3 from = own - ring.object.position;
    const float along = fl::dot(from, axis), side = along < 0 ? -1.0f : 1.0f;
    const float off_axis = fl::length(from - axis * along);
    if (off_axis < std::fabs(along) * 0.6f) {  // it lies ahead well enough: through its middle without a stop
        through = true;
        return ring.object.position - fl::normalize(from) * kThrough;
    }
    through = off_axis <= kOnAxis && std::fabs(along) <= kFront + 100;
    return ring.object.position + axis * (side * (through ? -kThrough : kFront));
}

// Where a thing of the sector is that the objective names, when it is one that is not flown to by an order.
bool thing_place(const Autopilot& pilot, const fl::MissionObjective& data, fl::Vec3& out, bool& through) {
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int found = data.kind == "rep_inst" ? sector.find(data.target) : -1;
    if (found < 0 || pilot.story().fleet().fighter(data.target)) return false;
    out = ring_goal(pilot.voyage.space().ship().position, sector.things[static_cast<size_t>(found)], through);
    return true;
}

// The race is started by the one who counts down: whoever flies before is out. After a lost first race the mission
// takes the ship back to the start by itself, for the second one.
bool held_back(Autopilot& pilot) {
    if (pilot.story().name() != "M06") return false;
    const std::set<std::string> waiting = fltest::waiting_triggers(pilot.story());
    bool hold = false;
    for (const char* back :
         {"tm_playerstops", "tm_P1_fliesback", "tm_reset_thn2", "tm_reset_thn3", "tm_cuttodex", "dst_dexstart"})
        hold = hold || waiting.count(back);
    if (waiting.count("dst_jumpthegun") || waiting.count("dst_jumpthegunfail"))
        hold = hold || fl::length(pilot.voyage.space().ship().position - fl::Vec3{-10880, 0, -11443}) < 100;
    if (hold) pilot.hands_off();
    return hold;
}

constexpr double kCarry = 5;
constexpr float kEscort = 300;  // flying with someone: this close
constexpr float kMarker = 60;   // missions count a marker reached well inside a circle of 80 to 150

bool keeps_through(Autopilot& pilot, const Course& course) {
    const Course::Carry& carry = course.carry;
    if (carry.objective.empty() || carry.objective == pilot.story().objective() || pilot.time > carry.until)
        return false;
    if (fl::length(pilot.voyage.space().ship().position - carry.point) < 120) return false;
    pilot.fly_to_point(carry.point, kRing);
    return true;
}

// An objective that names no place ("fly to him"): the one the mission has to do with is the friend of the story.
bool follow_friend(Autopilot& pilot) {
    const bool meeting = pilot.story().objective() == "nn_fly2quint";
    for (const char* name : {"TL_h_gunship", "quint"}) {
        if (meeting && std::string(name) != "quint") continue;
        const fl::Fighter* other = pilot.story().fleet().fighter(name);
        if (!other || !other->alive) continue;
        pilot.fly_to_point(other->ship.position, kEscort);
        return true;
    }
    return false;
}

// The way to the ambush is flown with the convoy (the player's ship is fast and would be the only one there),
// only the last stretch is flown ahead of it: the guns of the enemy then go for the nearest, and that is the player.
bool objective_with_convoy(Autopilot& pilot) {
    constexpr float kAhead = 700;
    const fl::Fighter* quint = pilot.story().fleet().fighter("quint");
    if (pilot.story().name() != "M06" || !quint || !quint->alive) return false;
    const bool ambush = pilot.story().objective() == "nn_gonav1";
    fl::Vec3 end;  // the enemy that waits there, or the hole
    if (ambush) {
        const fl::Fighter* enemy = pilot.story().fleet().fighter("TL_h_gunship");
        if (!enemy) return false;
        end = enemy->ship.position;
    } else if (pilot.story().objective() == "nn_goBr04hole") {
        const fl::Sector& sector = pilot.voyage.space().sector();
        const int hole = sector.find("Br05_to_Br04_hole");
        if (hole < 0) return false;
        end = sector.things[static_cast<size_t>(hole)].object.position;
    } else {
        return false;
    }
    if (ambush && fl::length(pilot.voyage.space().ship().position - end) < kAhead) return false;
    // the convoy follows the player: a little ahead of it, towards the end; at the ambush far ahead, so that the
    // enemy that is not shot at yet takes the player for the nearest one
    const fl::Vec3 way = fl::normalize(end - quint->ship.position);
    pilot.fly_to_point(quint->ship.position + way * 1500.0f, kEscort);
    return true;
}

constexpr std::array kRings = {4, 19, 5, 6, 7, 8, 9, 10, 11, 20, 12, 13, 14, 21, 15, 22, 16, 23, 17};

// Notes the rings the rival has come through.
void watch_the_rival(const Autopilot& pilot, Course& course, const fl::Fighter& rival) {
    constexpr float kPassed = 250;
    const fl::Sector& sector = pilot.voyage.space().sector();
    for (size_t ring = course.rival; ring < std::min(course.rival + 2, kRings.size()); ++ring) {
        const int next = sector.find("Br05_track_ring_" + std::to_string(kRings[ring]));
        if (next < 0) continue;
        const fl::Vec3 place = sector.things[static_cast<size_t>(next)].object.position;
        if (fl::length(place - rival.ship.position) < kPassed) course.rival = ring + 1;
    }
}

// The platforms and the rival's friends open fire on a player who leads in the last third of the race (triggers
// dst_P1_winning* of the mission), and that is more than the first ship stands. So the rival goes first through every
// ring up to the last of these and is overtaken after it, as the guides advise (docs/loesungsweg.md).
bool lets_the_rival_lead(Autopilot& pilot, Course& course, const std::string& target, fl::Vec3 ring) {
    constexpr float kWait = 500;
    constexpr double kPatience = 22;  // the mission gives up on a player 30 s after the last ring
    if (pilot.story().objective() == "mlog_3") course.rival = 0;
    const fl::Fighter* rival = pilot.story().fleet().fighter("dexter");
    if (!rival || course.rival >= kRings.size()) return false;
    watch_the_rival(pilot, course, *rival);
    if (course.ring != target) {
        course.ring = target;
        course.ring_since = pilot.time;
    }
    const int number = std::atoi(target.c_str() + target.rfind('_') + 1);
    const auto mine = static_cast<size_t>(std::find(kRings.begin(), kRings.end(), number) - kRings.begin());
    if (mine == kRings.size() || mine < course.rival) return false;
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    if (fl::length(ring - at) > kWait || pilot.time - course.ring_since > kPatience) return false;
    pilot.fly_to_point(ring, 0.0f);  // turned towards it, but braking
    pilot.voyage.release('W');
    pilot.voyage.release(re::kVkTab);
    pilot.voyage.press('S');
    return true;
}

// Where the way is straight the race is flown at full speed: the rival has to be overtaken before the end.
void race_on(Autopilot& pilot, fl::Vec3 goal) {
    const fl::ShipState& ship = pilot.voyage.space().ship();
    const float ahead = fl::dot(fl::normalize(goal - ship.position), fl::forward_of(ship));
    if (ahead > 0.8f) pilot.voyage.press(re::kVkTab);
    if (ahead < 0.5f) return;
    pilot.voyage.release('S');
    pilot.voyage.press('W');
}

// To the thing itself, or to the gate towards its system.
bool docks(Autopilot& pilot, const fl::Install& install, const fl::MissionObjective& data) {
    const std::string here = pilot.voyage.space().sector().system;
    if (!data.system.empty() && !fl::same_name(data.system, here)) {
        const std::string gate = gate_towards(install, here, data.system);
        if (!gate.empty()) pilot.order_to(gate, re::kVkF3);
        return true;
    }
    if (!may_take(pilot, data.target)) return false;
    pilot.order_to(data.target, re::kVkF3);
    return true;
}

bool keeps_off_the_battleship(Autopilot& pilot) {
    // the one that uncloaks at the lane to Holman: to the unfinished lane at once, not only when Tobias says so
    const fl::Fighter* ambush = pilot.story().fleet().fighter("rh_battleship_force_wing2");
    if (pilot.story().objective() == "mlog_take_the_tradelane_to_the_tau29_gate" && ambush && ambush->cloak < 1) {
        const fl::Sector& sector = pilot.voyage.space().sector();
        const int lane = sector.find("Bw10_Trade_Lane_Ring_Construct_A_8");
        if (lane < 0) return false;
        if (pilot.voyage.space().current_order() == fl::Order::Dock) pilot.voyage.cancel();  // Escape, or it flies on
        pilot.fly_to_point(sector.things[static_cast<size_t>(lane)].object.position, 300);
        return true;
    }
    const fl::Fighter* ship = battleship_of_the_fleet(pilot);
    if (!ship) return false;
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    pilot.fly_to_point(at + fl::normalize(at - ship->ship.position) * 3000, 100);
    return true;
}

bool go_to_objective(Autopilot& pilot, const fl::Install& install, Course& course) {
    const fl::Story& story = pilot.story();
    if (sinks_the_gunboat(pilot)) return true;
    if (keeps_off_the_battleship(pilot) || stay_with_friend(pilot) || behind_the_escort(pilot)) return true;
    const fl::MissionObjective* data = story.objective_data();
    if (!data) return fleeing(pilot) && follow_friend(pilot);
    fl::Vec3& goal = course.goal;
    fl::Vec3 place;
    if (data->kind == "rep_inst" && docks(pilot, install, *data)) return true;
    if (held_back(pilot)) return true;
    if (keeps_through(pilot, course)) return true;
    float arrive = data->kind == "navmarker" ? kMarker : 300.0f;
    if (pilot.objective_place(place)) goal = place;
    bool through = false;
    if (thing_place(pilot, *data, place, through)) {
        if (racing(pilot) && lets_the_rival_lead(pilot, course, data->target, place)) return true;
        goal = place;
        arrive = kRing;
        if (through) course.carry = {story.objective(), place, pilot.time + kCarry};
    }
    if (objective_with_convoy(pilot)) return true;
    if (data->kind == "ids" && follow_friend(pilot)) return true;
    if (goal.x != 0 || goal.y != 0 || goal.z != 0) pilot.fly_to_point(goal, arrive);
    if (racing(pilot)) race_on(pilot, goal);
    return true;
}

std::string wanted_room(const Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    if (story.name() == "M05" && fl::same_name(pilot.voyage.docked(), "Br03_01_Base"))
        return objective == "path" ? "Bar" : "";
    if (story.name() == "M05" && fl::same_name(pilot.voyage.docked(), "Br04_01_Base") && objective == "mlog_1")
        return "Equipment";
    if (story.name() == "M05" && fl::same_name(pilot.voyage.docked(), "Br04_01_Base") &&
        fltest::waiting_triggers(story).count("mission_succeed"))  // the end: in to Tobias and out again
        return fl::same_name(pilot.voyage.visit()->room(), "Equipment") ? "Bar" : "Equipment";
    if (story.name() == "M06" && fl::same_name(pilot.voyage.docked(), "Br05_01_Base") && objective == "mlog_54755")
        return "Bar";
    if (story.name() == "M07" && fl::same_name(pilot.voyage.docked(), "Br04_01_Base") && objective.empty())
        return "Equipment";
    if (story.name() == "M07" && objective.empty() && fl::same_name(pilot.voyage.docked(), "Bw08_01_Base"))
        return fl::same_name(pilot.voyage.visit()->room(), "Bar") ? "Deck" : "Bar";
    if (story.name() == "M07" && fl::same_name(pilot.voyage.docked(), "Ku03_01_Base"))  // in, and out of the bar again
        return fl::same_name(pilot.voyage.visit()->room(), "Bar") ? "Trader" : "Bar";
    return "";
}

Autopilot story_pilot(fl::Voyage& voyage, const fl::Install& install) {
    Autopilot pilot(voyage);
    pilot.room = wanted_room;
    pilot.mend_pause = 0.1;  // M06's ambush is lost with one use in three seconds
    pilot.flees = fleeing;
    auto course = std::make_shared<Course>();
    pilot.flight = [&install, course](Autopilot& self) { go_to_objective(self, install, *course); };
    pilot.pictures = "m05";
    return pilot;
}

}  // namespace

fltest::Autopilot fltest::pilot_m05_m07(fl::Voyage& voyage, const fl::Install& install) {
    return story_pilot(voyage, install);
}
