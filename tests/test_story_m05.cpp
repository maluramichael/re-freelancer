// The story missions M05, M06 and M07: first through the stand-in player (tests/mission_player.h), which gives the
// runner what it needs without flying, then flown by the autopilot (tests/story_pilot.h) from the first order to the
// success. Each starts directly with Voyage::begin_mission and the player on the base where the mission before ends.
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
#include "mission_player.h"
#include "re/test.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using re::test::check;

std::string listed(const std::set<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += " " + name;
    return out;
}

std::map<std::string, fl::Vec3> things_of(const fl::Install& install, const std::vector<std::string>& systems) {
    std::map<std::string, fl::Vec3> things;
    for (const std::string& system : systems)
        for (const fl::SystemObject& object : fl::load_system(install, system).objects)
            things[object.nickname] = object.position;
    return things;
}

// The player begins on `base`, the mission plays to its end.
void stand_in(const fl::Install& install, const std::string& name, const std::string& base) {
    const fl::Mission mission = fl::load_mission(install, name);
    check(fl::mission_unhandled(mission).empty(), name + " unhandled:" + listed(fl::mission_unhandled(mission)));
    fltest::MissionPlayer player(
        things_of(install, {"Br01", "Br03", "Br04", "Br05", "Bw01", "Bw08", "Bw09", "Bw10", "Ku03"}), base);
    fl::MissionRunner runner(mission, player);
    player.play(runner);
    std::string waiting;
    for (const fl::MissionTrigger* trigger : runner.waiting()) waiting += " " + trigger->nickname;
    const bool failed = runner.outcome() == fl::MissionOutcome::Failed;
    check(runner.outcome() == fl::MissionOutcome::Succeeded,
          name + " reaches its success" + (failed ? ", it failed" : "") + "; still waiting:" + waiting);
    check(runner.unknown().empty(), name + " unknown while running:" + listed(runner.unknown()));
    check(runner.not_done().empty(), name + " not done:" + listed(runner.not_done()));
}

}  // namespace

RE_TEST_DATA(data_story_m05_stand_in) {
    stand_in(fl::open_install(game_dir), "M05", "Br04_01_Base");
}

RE_TEST_DATA(data_story_m06_stand_in) {
    stand_in(fl::open_install(game_dir), "M06", "Br04_01_Base");
}

RE_TEST_DATA(data_story_m07_stand_in) {
    stand_in(fl::open_install(game_dir), "M07", "Br04_01_Base");
}

namespace {

using fltest::kF3;

// The gate to take in `from` to come towards `to`: found by walking the jump gates of the systems.
std::string gate_towards(const fl::Install& install, const std::string& from, const std::string& to) {
    std::map<std::string, std::string> first_gate;  // system reached -> the gate to take in `from`
    std::vector<std::string> queue{from};
    first_gate[fl::lower(from)] = "";
    for (size_t i = 0; i < queue.size(); ++i) {
        for (const fl::SystemObject& object : fl::load_system(install, queue[i]).objects) {
            const std::string next = fl::lower(object.goto_system);
            if (object.goto_system.empty() || first_gate.count(next)) continue;
            first_gate[next] = queue[i] == from ? object.nickname : first_gate[fl::lower(queue[i])];
            queue.push_back(object.goto_system);
        }
    }
    const auto found = first_gate.find(fl::lower(to));
    return found == first_gate.end() ? "" : found->second;
}

// Flies where the objective says: to a thing of the system (a ring, a gate, a base), through the gates to another
// system, to a ship or a marker.
// What the pilot carries from one step to the next. The calls on the way ("keep going") change the objective to one
// without a place: the last place stays the goal.
struct Course {
    fl::Vec3 goal;
    std::string objective;  // the last that was flown for, and since when
    double since = 0;
    // The ring that is being flown through: the point beyond it, until when the way through goes on whatever the
    // objective says (it counts a ring as passed before the ship is through it).
    struct Carry {
        std::string objective;
        fl::Vec3 point;
        double until = 0;
    } carry;
};

// The ring race of M06: the objectives mlog_3 to mlog_21 are its rings. Nothing is shot at, the platforms and the
// rival are friends who must not be hit.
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
    const fl::Fighter* near = pilot.voyage.skirmish().battle().find(enemy);
    const fl::Vec3 from = near ? near->ship.position : pilot.voyage.space().ship().position;
    pilot.fly_to_point(guard + fl::normalize(guard - from) * kBehind, 300);
    return true;
}

// The fights that are not for the player's ship (its guns do not hurt heavy fighters before it is shot to pieces):
// the friends that cannot be killed do them, the player stays out of it.
bool fleeing(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    if (ambushed(pilot)) return true;
    return objective == "mlog_22835" || objective == "mlog_22850" || objective == "mlog_22910" ||
           objective == "mlog_22880" || objective == "nn_gonav1" || objective == "nn_killhostiles" || racing(pilot);
}

// While the friends fight: stay with them. Later the way leads on.
bool stay_with_friend(Autopilot& pilot) {
    const fl::Fighter* guard = pilot.story().fleet().fighter("q_escort3");
    if (pilot.story().objective() == "nn_killhostiles" && guard) {
        // they wait until someone comes close (assumed, see waits()): lead the guard up to them, then stay with it
        const fl::Fighter* enemy = pilot.story().fleet().fighter("holeboy1");
        const bool far = enemy && fl::length(enemy->ship.position - guard->ship.position) > 2300;
        pilot.fly_to_point(far ? enemy->ship.position : guard->ship.position, far ? 2000.0f : 600.0f);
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

// The race is started by the one who counts down: whoever flies before is out.
bool held_back(const Autopilot& pilot, Course& course) {
    constexpr double kCountdown = 8;
    if (pilot.story().objective() != course.objective) {
        course.objective = pilot.story().objective();
        course.since = pilot.time;
    }
    return pilot.story().name() == "M06" && course.objective == "mlog_3" && pilot.time - course.since < kCountdown;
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

bool go_to_objective(Autopilot& pilot, const fl::Install& install, Course& course) {
    const fl::Story& story = pilot.story();
    if (stay_with_friend(pilot) || behind_the_escort(pilot)) return true;
    const fl::MissionObjective* data = story.objective_data();
    if (!data) return fleeing(pilot) && follow_friend(pilot);
    fl::Vec3& goal = course.goal;
    const std::string here = pilot.voyage.space().sector().system;
    if (data->kind == "rep_inst" && !data->system.empty() && !fl::same_name(data->system, here)) {
        const std::string gate = gate_towards(install, here, data->system);
        if (gate.empty()) return false;
        pilot.order_to(gate, kF3);
        return true;
    }
    fl::Vec3 place;
    if (data->kind == "rep_inst" && may_take(pilot, data->target)) {
        pilot.order_to(data->target, kF3);
        return true;
    }
    if (held_back(pilot, course)) return true;
    if (keeps_through(pilot, course)) return true;
    float arrive = data->kind == "navmarker" ? kMarker : 300.0f;
    if (pilot.objective_place(place)) goal = place;
    bool through = false;
    if (thing_place(pilot, *data, place, through)) {
        goal = place;
        arrive = kRing;
        if (through) course.carry = {story.objective(), place, pilot.time + kCarry};
    }
    if (objective_with_convoy(pilot)) return true;
    if (data->kind == "ids" && follow_friend(pilot)) return true;
    if (goal.x || goal.y || goal.z) pilot.fly_to_point(goal, arrive);
    return true;
}

std::string wanted_room(const Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    if (story.name() == "M05" && fl::same_name(pilot.voyage.docked(), "Br03_01_Base"))
        return objective == "path" ? "Bar" : "";
    if (story.name() == "M05" && fl::same_name(pilot.voyage.docked(), "Br04_01_Base") && objective == "mlog_1")
        return "Equipment";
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

// The mission begins directly, the player on the base where the mission before it ends.
void fly_mission(const std::string& game_dir, const std::string& name, const std::string& base) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission(name, nullptr);
    voyage.land(base);
    Autopilot pilot = story_pilot(voyage, install);
    fltest::play_through(voyage, pilot, name);
}

}  // namespace

FL_LONG_FLIGHT(data_story_m05_flown) {
    fly_mission(game_dir, "M05", "Br04_01_Base");
}

FL_LONG_FLIGHT(data_story_m06_flown) {
    fly_mission(game_dir, "M06", "Br04_01_Base");
}

FL_LONG_FLIGHT(data_story_m07_flown) {
    fly_mission(game_dir, "M07", "Br04_01_Base");
}
