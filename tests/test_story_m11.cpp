// M11 to M13, the end of the story: first through the stand-in (tests/mission_player.h), then flown by the autopilot.
#include <map>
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

// The plans of the three missions. Each one reads what a player sees (the objective, the room, the ships) and gives
// the orders a player gives.
std::string wanted_room(const Autopilot& pilot) {
    const std::string& name = pilot.story().name();
    const std::string& base = pilot.voyage.docked();
    if (name == "M12") {
        if (fl::same_name(base, "St02_01_base") && fl::same_name(pilot.voyage.visit()->room(), "deck")) return "";
        return "Bar";
    }
    const std::string& room = pilot.voyage.visit()->room();
    if (name == "M11") {  // the offer is made in a room that no door leads to; once it is taken one stands on the deck
        if (fl::same_name(base, "Li04_06_base")) return fl::same_name(room, "Deck2") ? "~" : "";
        return "";
    }
    if (name == "M13" && fl::same_name(base, "st01_01_base")) {
        if (pilot.story().objective() != "launch") return "~";
        return fl::same_name(room, "Equipment") ? "Planetscape" : "";
    }
    if (name == "M13") return "Bar";
    return "Bar";
}

bool talks(const Autopilot&) {
    return true;
}

bool flees(const Autopilot&) {
    return false;
}

// The ships of the Walkers lead to the gate of Li01 and then through the escape of Li05: the wing flies with them.
bool stays_with_walker(const std::string& objective) {
    return objective == "mlog_13" || objective == "mlog_20" || objective == "mlog_16";
}

void fly(Autopilot& pilot) {
    const fl::MissionObjective* objective = pilot.story().objective_data();
    if (const fl::Fighter* walker =
            stays_with_walker(pilot.story().objective()) ? pilot.story().fleet().fighter("walker1") : nullptr) {
        pilot.fly_to_point(walker->ship.position, 1200);  // the ships of the Walkers lead to the gate: stay with them
        return;
    }
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int thing = objective && objective->kind == "rep_inst" ? sector.find(objective->target) : -1;
    const fl::Permits& permits = pilot.voyage.space().permits();
    if (thing >= 0 && sector.things[thing].dockable && permits.dock_maneuver &&
        permits.may_dock(sector.things[thing].object.nickname)) {  // a hole, a gate or a base: the ship docks
        pilot.order_to(objective->target, fltest::kF3);
        return;
    }
    fl::Vec3 place;
    if (thing < 0 && objective && fl::same_name(objective->target, "satellite") && pilot.objective_place(place)) {
        pilot.fly_to_point(place, 6000);  // let the wing come: stay out of the guns
    } else if (thing >= 0) {
        place = sector.things[thing].object.position;
        pilot.fly_to_point(place, 600);
    } else if (pilot.objective_place(place)) {
        pilot.fly_to_point(place, 600);
    }
}

Autopilot m11_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.pictures = "m11";
    pilot.room = wanted_room;
    pilot.talks = talks;
    pilot.flees = flees;
    pilot.flight = fly;
    return pilot;
}

// What the autopilot has to have seen to count as "got this far". Each of the three missions is flown to the point
// where the starter ship, the one a player has, is no longer enough (see docs/formate.md, "M11 bis M13 im Spiel").
struct Milestone {
    const char* mission;
    const char* objective;  // shown when it is reached, "" for: the one shown before is done
    const char* place;      // the base or system the ship is in then, "" for any
    double within;          // game seconds
};

void flown_to(const std::string& game_dir, const Milestone& milestone) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission(milestone.mission, nullptr);
    Autopilot pilot = m11_pilot(voyage);
    bool reached = false, shown = false;  // shown: some objective was there, so "" later means it was done
    while (!reached && pilot.time < milestone.within && voyage.story() && voyage.story()->name() == milestone.mission &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running) {
        pilot.step();
        const std::string& objective = pilot.story().objective();
        shown = shown || !objective.empty();
        reached = objective == milestone.objective && (*milestone.objective != 0 || shown) &&
                  (*milestone.place == 0 || fl::same_name(voyage.docked(), milestone.place));
    }
    check(reached, std::string(milestone.mission) + " flown to objective " + milestone.objective + " " +
                       milestone.place + " within " + std::to_string(static_cast<int>(milestone.within)) + " s; at " +
                       std::to_string(static_cast<int>(pilot.time)) + " s the objective is " +
                       pilot.story().objective());
}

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

void stand_in(const fl::Install& install, const std::string& name, const std::string& base,
              const std::vector<std::string>& systems) {
    const fl::Mission mission = fl::load_mission(install, name);
    check(fl::mission_unhandled(mission).empty(), name + " unhandled:" + listed(fl::mission_unhandled(mission)));
    fltest::MissionPlayer player(things_of(install, systems), base);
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

RE_TEST_DATA(data_mission_m11_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M11", "Li04_06_base", {"Li04", "Li01", "Li05"});
}

RE_TEST_DATA(data_mission_m12_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M12", "Li01_15_base", {"Li01", "St01", "St02", "St02c"});
}

RE_TEST_DATA(data_mission_m13_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M13", "St01_01_base", {"St01", "St03", "St03b"});
}

// ponytail: the three flown tests stop at a milestone, not at the success. The starter ship dies in the fights that
// follow (docs/formate.md), and a stronger ship is not something the story gives a player at this point.
FL_LONG_FLIGHT(data_story_m11_flown_to_escape) {
    flown_to(game_dir, {"M11", "mlog_20", "", 3000});
}

FL_LONG_FLIGHT(data_story_m12_flown_to_lair) {
    flown_to(game_dir, {"M12", "", "", 100});
}

FL_LONG_FLIGHT(data_story_m13_flown_to_defence) {
    flown_to(game_dir, {"M13", "Cap1", "", 120});
}
