// The story missions M08 to M10 played by our autopilot (tests/story_pilot.h), each started directly with
// begin_mission: the player orders only what a player can, nothing is set in the game.
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/text.h"
#include "data/dealer.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/save.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/mission.h"
#include "game/voyage.h"
#include "mission_player.h"
#include "re/test.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using fltest::kF3;
using fltest::kRightButton;
using fltest::play_through;

// What the runner has said so far: the story goes on at once after a success, so it is kept here.
struct Books {
    std::set<std::string> not_done, unknown;
};

Books& books() {
    static Books kept;
    return kept;
}

// M09 shows an objective its file does not define (the file is as it is; the screen shows nothing then).
std::string unexpected(const std::set<std::string>& unknown) {
    std::string out;
    for (const std::string& word : unknown)
        if (word != "objective mlog_dock_with_base") out += " " + word;
    return out;
}

void keep_books(const Autopilot& pilot) {
    books().not_done = pilot.story().runner().not_done();
    books().unknown = pilot.story().runner().unknown();
}

// The bar of each base of the mission; at the arch of Ku07: bar, deck again, then out (the story hands out its scenes
// in that order). Back on Ku06 one stays: the story ends there.
std::string room_m09(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    const std::string room = pilot.voyage.visit() ? pilot.voyage.visit()->room() : "";
    if (fl::same_name(pilot.voyage.docked(), "Ku07_02_Base")) {
        for (const std::string& trigger : fltest::waiting_triggers(pilot.story())) {
            if (trigger == "lce_bar_Ku07_02") return "Bar";
            if (trigger.rfind("lce_deck_Ku07_02", 0) == 0) return "Deck";
        }
        return "";
    }
    // back at the dragon base the mission ends on leaving the cityscape
    static bool seen_city = false;
    if (objective == "mlog_dock_with_the_dragonbase" && pilot.voyage.visit()) {
        if (fl::same_name(room, "Cityscape")) seen_city = true;
        return seen_city ? "Bar" : "Cityscape";
    }
    if (objective == "mlog_meet_ozu_in_the_bar" || objective.empty()) return "Bar";
    if (objective == "mlog_awaiting_objective") return "~";
    return "";
}

// M10: the bar of each base, once (the scenes of the story are in the bars), then out again. In Kyoto and on New Berlin
// the story waits for the player to come into the bar. Who stands there and is still waited for goes out and in again:
// he is there since the mission before, or a scene put him there in the last tick and the story has not seen it yet.
std::string room_m10(const Autopilot& pilot) {
    static std::set<std::string> seen;
    // The end: M11 is offered in the room behind the dock of the Osiris, and no door leads back to it.
    if (fl::same_name(pilot.voyage.docked(), "Li04_06_base")) return "~";
    const std::string room = pilot.voyage.visit() ? pilot.voyage.visit()->room() : "";
    const std::set<std::string> waiting = fltest::waiting_triggers(pilot.story());
    if ((waiting.count("lce_barKu06_01") != 0 && fl::same_name(pilot.voyage.docked(), "Ku06_01_Base")) ||
        (waiting.count("lce_Rh0101_bar") != 0 && fl::same_name(pilot.voyage.docked(), "Rh01_01_Base")))
        return fl::same_name(room, "Bar") ? "Cityscape" : "Bar";
    if (fl::same_name(room, "Bar")) seen.insert(pilot.voyage.docked());
    return seen.count(pilot.voyage.docked()) ? "" : "Bar";
}

std::string wanted_room(const Autopilot& pilot) {
    keep_books(pilot);
    const std::string& objective = pilot.story().objective();
    if (pilot.story().name() == "M08") {
        if (objective == "land_end") return "~";
        if (objective == "land" || objective == "path" || objective.empty()) return "Bar";
        return "";
    }
    if (pilot.story().name() == "M09") return room_m09(pilot);
    if (pilot.story().name() == "M10") return room_m10(pilot);
    return "Bar";
}

bool talks(const Autopilot& pilot) {
    keep_books(pilot);
    return pilot.story().objective() == "land" || pilot.story().objective() == "path" ||
           pilot.story().objective().empty();
}

// M10's end: at the shipyards one of the new ships has to be hit before the story goes on. The nearest, or none.
const fl::Fighter* new_ship(const Autopilot& pilot) {
    if (pilot.story().name() != "M10" || !pilot.story().objective().empty()) return nullptr;
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const fl::Fighter* nearest = nullptr;
    for (const std::string& name : pilot.story().fleet().names()) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        // one the player sits inside cannot be aimed at
        if (name.rfind("Experimental_Ship_", 0) == 0 && name.find("Yard") == std::string::npos && ship->alive &&
            fl::length(ship->ship.position - at) > 400 &&
            (!nearest || fl::length(ship->ship.position - at) < fl::length(nearest->ship.position - at)))
            nearest = ship;
    }
    return nearest;
}

// M10: the one to be followed after the base of Rh04, if he is farther than that; the story fails at 6000.
const fl::Fighter* lost_guide(const Autopilot& pilot, float farther) {
    if (pilot.story().objective() != "NNObj_23905") return nullptr;
    const fl::Fighter* guide = pilot.story().fleet().fighter("Von_Claussen");
    const bool lost = guide && fl::length(guide->ship.position - pilot.voyage.space().ship().position) > farther;
    return lost ? guide : nullptr;
}

// M10's great battle at the start, the hardest place of that mission: fought in and out (draws_back).
bool in_the_sigma_battle(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    return pilot.story().name() == "M10" && (objective == "NNObj_23832" || objective == "NNObj_23833");
}

bool flees(const Autopilot& pilot) {
    keep_books(pilot);
    const std::string& objective = pilot.story().objective();
    return (pilot.story().name() == "M08" && (objective == "defend" || objective == "defend_transport")) ||
           (pilot.story().name() == "M09" &&
            (objective == "mlog_destroy_the_tekagi_patrol" || objective == "mlog_destroy_the_generators" ||
             objective == "mlog_dock_with_arch" || objective == "mlog_take_the_jumphole_back_to_ku06")) ||
           in_the_sigma_battle(pilot) || lost_guide(pilot, 3000) || new_ship(pilot);
}

bool waits_for(const Autopilot& pilot, const char* trigger) {
    for (const fl::MissionTrigger* waiting : pilot.story().runner().waiting())
        if (waiting->nickname == trigger) return true;
    return false;
}

// Flies from the nearest enemy; the allies, who cannot be sunk, have the fight to themselves.
void run_away(Autopilot& pilot) {
    const fl::Battle& battle = pilot.voyage.skirmish().battle();
    const int own = pilot.voyage.skirmish().player();
    const fl::Fighter* enemy = battle.find(battle.nearest_enemy(own));
    if (!enemy) return;
    const fl::Vec3 at = battle.find(own)->ship.position;
    pilot.fly_to_point(at + fl::normalize(at - enemy->ship.position) * 8000, 500.0f);
}

// Stays at that distance from a ship, on the side the player is on now.
void stand_off(Autopilot& pilot, const std::string& ship, float distance) {
    const fl::Fighter* other = pilot.story().fleet().fighter(ship);
    if (!other) return;
    const fl::Vec3 own = pilot.voyage.space().ship().position;
    const fl::Vec3 away = fl::normalize(own - other->ship.position);
    pilot.fly_to_point(other->ship.position + away * distance, 300);
}

// The nearest of these ships that is still there, nullptr if none is.
const fl::Fighter* nearest_of(const Autopilot& pilot, std::initializer_list<const char*> names) {
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const fl::Fighter* nearest = nullptr;
    for (const char* name : names) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        if (ship && ship->alive &&
            (!nearest || fl::length(ship->ship.position - at) < fl::length(nearest->ship.position - at)))
            nearest = ship;
    }
    return nearest;
}

const fl::Fighter* platform_to_fight(const Autopilot& pilot) {
    if (pilot.story().objective() != "destroy_platforms") return nullptr;
    return nearest_of(pilot, {"hostile_platform1", "hostile_platform2"});
}

void fly_m08(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    // the first ship leaves the platforms to the allies
    const fl::Fighter* own = pilot.voyage.skirmish().battle().find(pilot.voyage.skirmish().player());
    const bool strong = own && own->spec.hull > 2500;
    for (const int held_key : {kRightButton, fltest::kTab}) pilot.voyage.release(held_key);
    if (objective == "land" || objective == "path" || objective == "launch" || objective == "mark_ring" ||
        objective == "Follow" || objective == "goto_ku06" || objective == "return" || objective == "return2" ||
        objective == "land_end")
        pilot.order_to(story.objective_data()->target, kF3);
    else if (objective == "search" && pilot.objective_place(place))
        pilot.fly_to_point(place, 3000.0f);  // the allies take the escort on, the player stays back
    else if (const fl::Fighter* platform = strong ? platform_to_fight(pilot) : nullptr)
        pilot.attack_run(*platform);
    else if (objective == "destroy_platforms")
        stand_off(pilot, "Transport1", waits_for(pilot, "near_transport") ? 3000.0f : 5000.0f);
    else if (objective == "capture" || objective == "defend" || objective == "defend_transport") {
        if (pilot.nearest_enemy() < 6000)
            run_away(pilot);
        else {
            pilot.hands_off();
            pilot.fly_with("Transport1");  // the allies escort it: stay in their midst
        }
    } else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 300.0f);
}

// The fight for the arch. The patrol: hunted near Ozu, whom the story does not let the player leave, and away from the
// arch. Then the generators, one after the other.
void fight_m09(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const bool patrol = story.objective() == "mlog_destroy_the_tekagi_patrol";
    // Ozu calls after 30 seconds beyond 3000 m and gives up on the player after another 30; near him it starts again.
    static double left = 0;
    static bool home = false;
    const fl::Fighter* ozu = story.fleet().fighter("Ozu");
    const float from_ozu = patrol && ozu ? fl::length(ozu->ship.position - at) : 0;
    if (from_ozu < 2400) home = false;
    if (from_ozu < 2900) left = pilot.time;
    if (pilot.time - left > 25) home = true;
    if (home && ozu) return pilot.fly_to_point(ozu->ship.position, 300.0f);
    // on the way to the arch the story fails a player who comes near it before the patrol is gone
    const fl::Fighter* arch = story.fleet().fighter("generator_1");
    if (pilot.draws_back({patrol ? 40.0 : 60.0, 5000, patrol ? arch : nullptr})) return;
    if (patrol) {
        if (arch && fl::length(arch->ship.position - at) < 10500)
            return pilot.fly_to_point(at + fl::normalize(at - arch->ship.position) * 3000, 300.0f);
        pilot.voyage.skirmish().hunt(true);
        return;
    }
    const fl::Fighter* target = nearest_of(pilot, {"generator_1", "generator_2", "generator_3", "generator_4"});
    if (target) pilot.attack_run(*target);
}

void fly_m09(Autopilot& pilot) {
    // what a fight held is let go: a held key would take the ship out of an order
    for (const int held : {kRightButton, static_cast<int>('A'), static_cast<int>('D')}) pilot.voyage.release(held);
    const fl::Story& story = pilot.story();
    const fl::MissionObjective* data = story.objective_data();
    if (!data) return;
    fl::Vec3 place;
    const std::string& objective = story.objective();
    const bool through = data->target.find("hole") != std::string::npos ||
                         objective.find("dock_with") != std::string::npos || objective == "path";
    if (objective == "mlog_destroy_the_tekagi_patrol" || objective == "mlog_destroy_the_generators") {
        fight_m09(pilot);
        return;
    }
    const bool nearby = pilot.objective_place(place) && fl::length(place - pilot.voyage.space().ship().position) < 800;
    if (through && (nearby || objective == "path"))  // the story allows the dock order only close up
        pilot.order_to(data->target, kF3);
    else if (through && pilot.objective_place(place))
        pilot.fly_to_point(place, 500.0f);
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 300.0f);
}

// M10: to the place of the objective; a thing to go through or dock with is flown up to, then ordered with F3.
void fly_m10(Autopilot& pilot) {
    pilot.voyage.release(kRightButton);
    pilot.voyage.release('S');
    if (!pilot.story().formation().empty()) return;  // the mission has the ship follow somebody
    if (in_the_sigma_battle(pilot)) {
        if (pilot.draws_back({60, 5000, nullptr})) return;
        if (pilot.nearest_enemy() < fltest::kDanger) {
            pilot.voyage.skirmish().hunt(true);
            return pilot.break_the_circle();
        }
    }
    if (const fl::Fighter* guide = lost_guide(pilot, 800)) {
        pilot.fly_to_point(guide->ship.position, 500.0f);
        return;
    }
    if (const fl::Fighter* ship = new_ship(pilot)) {
        // near enough it brakes and only turns the nose: a point within reach would let the steering rest
        const bool nearby = fl::length(ship->ship.position - pilot.voyage.space().ship().position) < 700;
        pilot.fly_to_point(ship->ship.position, nearby ? 0.0f : 600.0f);
        if (nearby) {
            pilot.voyage.press('S');
            pilot.voyage.press(kRightButton);
        }
        return;
    }
    const fl::MissionObjective* data = pilot.story().objective_data();
    fl::Vec3 place;
    if (data && pilot.story().objective() == "path") {
        pilot.order_to(data->target, kF3);
        return;
    }
    if (!data || !pilot.objective_place(place)) return;
    const bool nearby = fl::length(place - pilot.voyage.space().ship().position) < 800;
    if (data->kind == "rep_inst" && nearby)
        pilot.order_to(data->target, kF3);
    else
        pilot.fly_to_point(place, data->kind == "rep_inst" ? 500.0f : 100.0f);  // a marker may sit at a trigger's edge
}

void fly(Autopilot& pilot) {
    if (pilot.story().name() == "M08") fly_m08(pilot);
    if (pilot.story().name() == "M09") fly_m09(pilot);
    if (pilot.story().name() == "M10") fly_m10(pilot);
}

Autopilot mission_pilot(fl::Voyage& voyage, const char* pictures) {
    Autopilot pilot(voyage);
    pilot.room = wanted_room;
    pilot.talks = talks;
    pilot.flees = flees;
    pilot.flight = fly;
    pilot.pictures = pictures;
    return pilot;
}

void fly_mission(const std::string& game_dir, const char* name) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    const bool armed = std::string(name) != "M08";
    if (armed) fltest::buy_ship(install, texts, voyage, fltest::kHawkShip);
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = mission_pilot(voyage, name);
    if (armed) {  // under the fire of capital ships and three fighters at once the kits are used early
        pilot.mend_below = 0.85f;
        pilot.mend_pause = 0.2;
    }
    books().not_done.clear();
    books().unknown.clear();
    play_through(voyage, pilot, name);  // the story goes on at once, so the books are kept while it runs
    std::string left;
    for (const std::string& act : books().not_done) left += " " + act;
    std::printf("%s not done:%s\n", name, left.c_str());
    re::test::check(unexpected(books().unknown).empty(),
                    std::string(name) + " unknown while running:" + unexpected(books().unknown));
}

}  // namespace

fltest::Autopilot fltest::pilot_m08_m10(fl::Voyage& voyage) {
    return mission_pilot(voyage, "m08");
}

FL_LONG_FLIGHT(data_story_m08_flown) {
    fly_mission(game_dir, "M08");
}

FL_LONG_FLIGHT(data_story_m09_flown) {
    fly_mission(game_dir, "M09");
}

namespace {

// The objects of the systems the mission passes through (their nicknames are unique among them).
std::map<std::string, fl::Vec3> things_of(const fl::Install& install, const std::vector<std::string>& systems) {
    std::map<std::string, fl::Vec3> things;
    for (const std::string& system : systems)
        for (const fl::SystemObject& object : fl::load_system(install, system).objects)
            things[object.nickname] = object.position;
    return things;
}

// The scripted player of tests/mission_player: all triggers that can fire do, the mission reaches its success.
void run_to_the_end(const std::string& game_dir, const char* name, const std::vector<std::string>& systems,
                    const std::string& base) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Mission mission = fl::load_mission(install, name);
    re::test::check(fl::mission_unhandled(mission).empty(), std::string(name) + " unhandled");
    fltest::MissionPlayer player(things_of(install, systems), base);
    fl::MissionRunner runner(mission, player);
    player.play(runner);
    std::string waiting;
    for (const fl::MissionTrigger* trigger : runner.waiting()) waiting += " " + trigger->nickname;
    const bool failed = runner.outcome() == fl::MissionOutcome::Failed;
    re::test::check(runner.outcome() == fl::MissionOutcome::Succeeded,
                    std::string(name) + " reaches its success" +
                        (failed ? ", it failed " + std::to_string(runner.outcome_ids()) : "") +
                        "; still waiting:" + waiting);
    re::test::check(unexpected(runner.unknown()).empty(),
                    std::string(name) + " unknown while running:" + unexpected(runner.unknown()));
}

}  // namespace

RE_TEST_DATA(data_mission_m08_runs_to_its_end) {
    run_to_the_end(game_dir, "M08", {"Ku01", "Ku04", "Ku06"}, "Ku01_05_base");
}

RE_TEST_DATA(data_mission_m09_runs_to_its_end) {
    run_to_the_end(game_dir, "M09", {"Ku06", "Ku07"}, "Ku06_01_base");
}

RE_TEST_DATA(data_mission_m10_runs_to_its_end) {
    run_to_the_end(game_dir, "M10", {"Ku06", "Ku07", "Bw05", "Rh01", "Rh02", "Rh04"}, "Ku06_01_base");
}

FL_LONG_FLIGHT(data_story_m10_flown) {
    fly_mission(game_dir, "M10");
}
