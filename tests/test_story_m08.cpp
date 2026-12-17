// The story missions M08 to M10 played by our autopilot (tests/story_pilot.h), each started directly with
// begin_mission: the player orders only what a player can, nothing is set in the game.
#include <cstdio>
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
using fltest::kF3;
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

// The arch of Ku07: deck, bar, deck again, then out (the story hands out its scenes in that order).
std::string room_m09(const Autopilot& pilot) {
    static bool seen_bar = false;
    const std::string& objective = pilot.story().objective();
    const std::string room = pilot.voyage.visit() ? pilot.voyage.visit()->room() : "";
    if (objective == "mlog_meet_ozu_in_the_bar" || objective.empty()) return "Bar";
    if (objective == "mlog_awaiting_objective" && pilot.voyage.docked() == "Ku06_01_Base") return "~";
    if (objective != "mlog_awaiting_objective") return "";
    if (fl::same_name(room, "Bar")) seen_bar = true;
    return seen_bar ? "" : "Bar";
}

// M10: the bar of each base, once (the scenes of the story are in the bars), then out again.
std::string room_m10(const Autopilot& pilot) {
    static std::set<std::string> seen;
    const std::string room = pilot.voyage.visit() ? pilot.voyage.visit()->room() : "";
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

// The hull is below the share where the player leaves the fight to the allies.
bool hurt(const Autopilot& pilot) {
    const fl::Fighter* own = pilot.voyage.skirmish().battle().find(pilot.voyage.skirmish().player());
    return own && (own->hull < own->spec.hull * 0.8f || own->shield < own->spec.shield.capacity * 0.3f);
}

// A ship of the other side, not a solar, is within that distance.
bool ships_near(const Autopilot& pilot, const char* prefix, float range) {
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    for (const std::string& name : pilot.story().fleet().names()) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        if (name.rfind(prefix, 0) == 0 && name.find("battleship") == std::string::npos && ship->alive &&
            fl::length(ship->ship.position - at) < range)
            return true;
    }
    return false;
}

bool flees(const Autopilot& pilot) {
    keep_books(pilot);
    const std::string& objective = pilot.story().objective();
    return (pilot.story().name() == "M08" && (objective == "defend" || objective == "defend_transport")) ||
           (pilot.story().name() == "M09" &&
            (objective == "mlog_destroy_the_tekagi_patrol" || objective == "mlog_destroy_the_generators") &&
            hurt(pilot));
}

bool waits_for(const Autopilot& pilot, const char* trigger) {
    for (const fl::MissionTrigger* waiting : pilot.story().runner().waiting())
        if (waiting->nickname == trigger) return true;
    return false;
}

// Takes the hands off the mouse flight, as a player does before choosing a formation.
void hands_off(Autopilot& pilot) {
    if (!pilot.mouse_flight) return;
    fl::Voyage& voyage = pilot.voyage;
    voyage.press(fltest::kSpace);
    voyage.release(fltest::kSpace);
    voyage.point(0, 0);
    pilot.mouse_flight = false;
    for (const int key : {static_cast<int>('W'), static_cast<int>('S'), fltest::kTab}) voyage.release(key);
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

void fly_m08(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    if (objective == "land" || objective == "path" || objective == "launch" || objective == "mark_ring" ||
        objective == "Follow" || objective == "goto_ku06" || objective == "return" || objective == "return2" ||
        objective == "land_end")
        pilot.order_to(story.objective_data()->target, kF3);
    else if (objective == "search" && pilot.objective_place(place))
        pilot.fly_to_point(place, 3000.0f);  // the allies take the escort on, the player stays back
    else if (objective == "destroy_platforms")
        stand_off(pilot, "Transport1", waits_for(pilot, "near_transport") ? 3000.0f : 5000.0f);
    else if (objective == "capture" || objective == "defend" || objective == "defend_transport") {
        if (pilot.nearest_enemy() < 6000)
            run_away(pilot);
        else {
            hands_off(pilot);
            pilot.fly_with("Transport1");  // the allies escort it: stay in their midst
        }
    } else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 300.0f);
}

// The fight at the arch: stay under Ozu's guns, where the story fails the player who leaves him, and go for the
// generators when nobody is after the player.
void fight_m09(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const fl::Fighter* ozu = story.fleet().fighter("Ozu");
    if (story.objective() == "mlog_destroy_the_tekagi_patrol") {
        if (ozu) pilot.fly_to_point(ozu->ship.position, hurt(pilot) ? 300.0f : 1200.0f);
        return;
    }
    const fl::Fighter* target = nullptr;
    for (const char* name : {"generator_1", "generator_2", "generator_3", "generator_4"})
        if (!target) target = story.fleet().fighter(name);
    if ((hurt(pilot) || ships_near(pilot, "tekagi_", 5000.0f)) && ozu)
        pilot.fly_to_point(ozu->ship.position, hurt(pilot) ? 300.0f : 900.0f);
    else if (target)
        pilot.fly_to_point(target->ship.position, 400.0f);
}

void fly_m09(Autopilot& pilot) {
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
    const bool near = pilot.objective_place(place) && fl::length(place - pilot.voyage.space().ship().position) < 800;
    if (through && (near || objective == "path"))  // the story allows the dock order only close up
        pilot.order_to(data->target, kF3);
    else if (through && pilot.objective_place(place))
        pilot.fly_to_point(place, 500.0f);
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 300.0f);
}

// M10: to the place of the objective; a thing to go through or dock with is flown up to, then ordered with F3.
void fly_m10(Autopilot& pilot) {
    const fl::MissionObjective* data = pilot.story().objective_data();
    fl::Vec3 place;
    if (data && pilot.story().objective() == "path") {
        pilot.order_to(data->target, kF3);
        return;
    }
    if (!data || !pilot.objective_place(place)) return;
    const bool near = fl::length(place - pilot.voyage.space().ship().position) < 800;
    if (data->kind == "rep_inst" && near)
        pilot.order_to(data->target, kF3);
    else
        pilot.fly_to_point(place, data->kind == "rep_inst" ? 500.0f : 300.0f);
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
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = mission_pilot(voyage, name);
    books().not_done.clear();
    books().unknown.clear();
    play_through(voyage, pilot, name);  // the story goes on at once, so the books are kept while it runs
    std::string left;
    for (const std::string& act : books().not_done) left += " " + act;
    std::printf("%s not done:%s\n", name, left.c_str());
    re::test::check(unexpected(books().unknown).empty(),
                    std::string(name) + " unknown while running:" + unexpected(books().unknown));
}

// Flies until the objective is the goal; true if it got there (the mission may go on, or end, after that).
bool fly_until(const std::string& game_dir, const char* name, const std::string& goal) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = mission_pilot(voyage, name);
    bool reached = false;
    while (!reached && pilot.time < fltest::kLongest &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running) {
        pilot.step();
        reached = voyage.story()->objective() == goal;
    }
    keep_books(pilot);
    std::printf("%s: %s after %d s, objective %s\n", name, reached ? "reached the goal" : "stopped",
                static_cast<int>(pilot.time), voyage.story()->objective().c_str());
    re::test::check(unexpected(books().unknown).empty(),
                    std::string(name) + " unknown while running:" + unexpected(books().unknown));
    return reached;
}

}  // namespace

FL_LONG_FLIGHT(data_story_m08_flown) {
    fly_mission(game_dir, "M08");
}

// ponytail: the fight at the arch is not won: the stock ship (1100 hull) and the two allies that cannot be sunk do not
// last against the defence wing and the waves that follow it; docs/formate.md has the numbers.
FL_LONG_FLIGHT(data_story_m09_flown_to_the_generators) {
    re::test::check(fly_until(game_dir, "M09", "mlog_destroy_the_generators"), "M09 flown to the generators");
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

// ponytail: flown as far as the fleet of Bw05 (two battleships of 69300 hull, cruisers, fighters), where the stock ship
// (1100 hull) has no way on without a cheat; the stand-in above runs the whole mission. docs/formate.md has the
// details.
FL_LONG_FLIGHT(data_story_m10_flown_to_the_fleet_of_bw05) {
    re::test::check(fly_until(game_dir, "M10", "NNObj_23830"), "M10 flown to the fleet of Bw05");
}
