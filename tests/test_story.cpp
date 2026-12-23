// The first story missions played by our autopilot (tests/story_pilot.h) from "New game" to their success. If the ship
// is destroyed, the game goes back to the mission's save point, as for a player.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "core/text.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/visit.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using fltest::current;
using fltest::kF2;
using fltest::kF3;
using fltest::kLongest;
using fltest::lose_ship;
using fltest::play_through;
using fltest::ships_of;
using fltest::waiting_triggers;
using re::test::check;

// M01a pays 750 more to a player who stays for the second wave of pirates. The autopilot leaves with the transport,
// so it usually does not get them; both are right.
int without_bonus(const fl::Voyage& voyage) {
    const int money = voyage.player().money;
    return money % 500 == 250 ? money - 750 : money;
}

std::string wanted_room(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    std::string wanted = "Bar";
    if (objective == "mlog_equip") wanted = "Equipment";
    if (objective == "mlog_54747" || objective == "mlog_meetking") wanted = "";  // launch
    if (pilot.story().name() == "M01b") wanted = "";
    const bool offered = pilot.story().name() == "M02" && objective != "meet_juni" && objective != "talk_to_juni";
    if (offered) wanted = "";
    if (offered && fl::same_name(pilot.voyage.docked(), "Li01_03_Base")) return "~";  // the story ends there by itself
    return wanted;
}

bool talks(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    return !(pilot.story().name() == "M02" && objective != "meet_juni" && objective != "talk_to_juni");
}

// Once the objective is to leave, the pirates keep coming: stay with the transport instead of fighting. In M02 it is
// the same on the way to the jump gate: whoever is still after the player is left behind.
bool flees(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    return objective == "mlog_21890" || objective == "mlog_21855" ||
           (pilot.story().name() == "M02" && objective == "goto_gate");
}

void second_mission(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    if (objective == "nn_22010")
        pilot.fly_with("gmg_leader");
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 600);
    else if (const fl::Fighter* king = story.fleet().fighter("escort"))
        pilot.fly_to_point(king->ship.position, 700);
}

void third_mission(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    if (objective == "meet_juni" || objective == "path" || objective == "talk_to_juni")
        pilot.order_to("dock_ring_Li01_01", kF3);
    else if (objective.rfind("take_tl", 0) == 0 || objective == "jump" || objective == "dock_li03_to_li01" ||
             objective == "goto_gate" || objective == "return" || objective == "dock_missouri")
        pilot.order_to(story.objective_data()->target, kF3);
    else if (!story.loot().empty())
        pilot.fly_to_point(story.loot().begin()->second, 60);
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 150);
    else if (const fl::Fighter* king = story.fleet().fighter("King"))
        pilot.fly_to_point(king->ship.position, 120);
}

void fly(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    if (story.name() == "M01b") {
        second_mission(pilot);
    } else if (story.name() == "M02") {
        third_mission(pilot);
    } else if (objective == "mlog_TL1" || objective == "mlog_stop") {
        pilot.order_to("Li01_Trade_Lane_Ring_146", kF2);
    } else if (objective == "mlog_dockTL") {
        pilot.order_to("Li01_Trade_Lane_Ring_146", kF3);
    } else if (objective == "mlog_21870") {
        pilot.order_to("Li01_02_dock_ring", kF3);
    } else if (objective == "mlog_meettransports" || objective == "mlog_21850" || objective == "mlog_21855" ||
               objective == "mlog_21860" || objective == "mlog_21865" || objective == "mlog_21890") {
        pilot.fly_with("transport1");
    }
}

Autopilot story_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.room = wanted_room;
    pilot.talks = talks;
    pilot.flees = flees;
    pilot.flight = fly;
    return pilot;
}

}  // namespace

fltest::Autopilot fltest::pilot_m01_m02(fl::Voyage& voyage) {
    return story_pilot(voyage);
}

RE_TEST_DATA(data_story_first_mission_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot = story_pilot(voyage);
    play_through(voyage, pilot, "M01a");
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "M01a ends docked at the second base: " + voyage.docked());
    check(current(voyage) == "M01b", "M01b follows: " + current(voyage));
    // 500 of a new game and the reward of the [Mission] section.
    check(without_bonus(voyage) == 500 + 2000, "pay of M01a: " + std::to_string(voyage.player().money));
}

RE_TEST_DATA(data_story_second_and_third_mission_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot = story_pilot(voyage);
    play_through(voyage, pilot, "M01a");
    play_through(voyage, pilot, "M01b");
    play_through(voyage, pilot, "M02");
    // M01a as above, 3500 from M01b and 5000 from M02: the reward of M01a is paid once.
    check(without_bonus(voyage) == 2500 + 3500 + 5000, "money before M03: " + std::to_string(voyage.player().money));
}

// Lost before its first save point, a mission begins again: the triggers and ships of the start are back, and its
// ships come again as they did.
RE_TEST_DATA(data_story_lost_before_its_first_save_point) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    voyage.advance(fl::kTick * 1.5);
    const std::set<std::string> waiting = waiting_triggers(*voyage.story());
    const std::set<std::string> ships = ships_of(*voyage.story());
    const std::string system = voyage.space().sector().system, docked = voyage.docked();
    Autopilot pilot = story_pilot(voyage);
    const auto spawns = [&] {
        while (pilot.time < kLongest && ships_of(*voyage.story()) == ships && voyage.story()->saved().empty())
            pilot.step();
        check(voyage.story()->saved().empty() && ships_of(*voyage.story()) != ships,
              "ships come before the first save point");
    };
    spawns();
    while (voyage.story()->paused()) voyage.press(fltest::kEnter);
    lose_ship(voyage);
    check(waiting_triggers(*voyage.story()) == waiting && ships_of(*voyage.story()) == ships,
          "the mission waits and is manned as at its start");
    check(voyage.space().sector().system == system && voyage.docked() == docked, "where it began");
    spawns();
}

namespace {

constexpr bool kEnglish = false;  // the language of the voyages below

// What M01a looks like when it has just saved for the second time: the file and what a load has to bring back.
struct SavePoint {
    std::string file, docked, system;
    std::set<std::string> waiting, ships;
};

SavePoint second_save_point(const fl::Install& install, const fl::Texts& texts) {
    SavePoint at;
    fl::Voyage voyage(install, texts, kEnglish);
    std::set<std::string> points;
    voyage.on_save([&](const fl::PlayerState& player) {
        if (player.resume.empty()) return;
        points.insert(player.resume);
        if (points.size() == 2) at.file = fl::player_text(player);
    });
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot = story_pilot(voyage);
    while (pilot.time < kLongest && at.file.empty() &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running)
        pilot.step();
    check(!at.file.empty(), "the mission saves at its second save point");
    at.waiting = fltest::waiting_triggers(*voyage.story());
    at.ships = fltest::ships_of(*voyage.story());
    at.docked = voyage.docked();
    at.system = voyage.space().sector().system;
    check(!at.ships.empty(), "ships of the mission are about at the save: " + std::to_string(at.ships.size()));
    return at;
}

// As "Load game" does it; `state` instead of the file's own, to load it without or with a damaged one.
void load(fl::Voyage& voyage, const fl::PlayerState& player, const fl::Bytes& state) {
    voyage.set_player(player);
    voyage.resume_mission(player.mission, player.resume, nullptr, state);
    check(voyage.story() && voyage.story()->saved() == player.resume, "the mission waits at its save point");
}

void loads_with_the_trigger_alone(const fl::Install& install, const fl::Texts& texts, const fl::PlayerState& player) {
    fl::Bytes damaged = player.state;
    damaged[damaged.size() / 2] ^= 1;
    for (const fl::Bytes& state : {fl::Bytes(), damaged}) {
        fl::Voyage old(install, texts, kEnglish);
        load(old, player, state);
        check(!old.story()->kept() && fltest::ships_of(*old.story()).empty() &&
                  fltest::waiting_triggers(*old.story()) == std::set<std::string>{player.resume},
              "without a whole state only the trigger waits");
    }
}

}  // namespace

// Saved at the mission's second save point, a new start loads that, finds the mission as it was and the autopilot plays
// on to the success: the way "Load game" goes. The file is read from its text, as the front end reads it. A file
// without the saved state, or with a damaged one, still loads: then only the trigger of the save point waits.
RE_TEST_DATA(data_story_goes_on_from_a_save_point) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const SavePoint at = second_save_point(install, texts);
    const fl::PlayerState player = fl::parse_player(fl::Bytes(at.file.begin(), at.file.end()));
    check(player.mission == "M01a" && !player.resume.empty() && player.done.empty() && !player.state.empty(),
          "a mission under way");
    loads_with_the_trigger_alone(install, texts, player);
    std::string first_places;
    {
        fl::Voyage once(install, texts, kEnglish);
        load(once, player, player.state);
        first_places = fltest::places_after(once, 10);
    }

    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState last;
    voyage.on_save([&](const fl::PlayerState& state) { last = state; });
    load(voyage, player, player.state);
    check(voyage.story()->kept(), "a loss after the load goes back to the loaded state");
    check(fltest::waiting_triggers(*voyage.story()) == at.waiting, "the triggers that waited at the save wait again");
    check(fltest::ships_of(*voyage.story()) == at.ships, "the ships of the save are there");
    check(voyage.docked() == at.docked && voyage.space().sector().system == at.system, "where it saved");
    check(fltest::places_after(voyage, 10) == first_places, "loaded twice, the same flight");
    check(voyage.story()->lost(), "lost after the load");
    check(fltest::waiting_triggers(*voyage.story()) == at.waiting && fltest::ships_of(*voyage.story()) == at.ships,
          "back at the save");
    Autopilot pilot = story_pilot(voyage);
    play_through(voyage, pilot, "M01a");  // the story goes on at once, so nothing may keep a reference into it
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "docked at the second base: " + voyage.docked());
    check(last.done == std::vector<std::string>{"M01a"} && last.mission.empty() && last.resume.empty(),
          "the save now says the mission is done");
}

// The ranks the original gives on the way through the story (docs/original.md); they open the dealers' goods.
RE_TEST(story_rank_follows_the_missions) {
    int before = 0;
    for (std::string mission = "M01a"; !mission.empty(); mission = fl::next_mission(mission)) {
        check(fl::rank_in_mission(mission) >= before, "never down, " + mission);
        before = fl::rank_in_mission(mission);
    }
    check(fl::rank_in_mission("M01a") == 0 && fl::rank_in_mission("m03") == 5 && before == 17, "start, M03, end");
    check(fl::rank_in_mission("") == 18, "after the story");
}

// On some bases the dealers have no room of their own: counters on the deck lead to them (virtual rooms).
RE_TEST_DATA(data_a_deck_leads_to_its_counters) {
    fl::Visit visit(fl::open_install(game_dir), "Ku05_01_base", kEnglish);
    for (const char* counter : {"Trader", "Equipment", "ShipDealer"}) {
        const std::vector<std::string> buttons = visit.buttons();
        check(std::any_of(buttons.begin(), buttons.end(),
                          [&](const std::string& place) { return fl::same_name(place, counter); }),
              std::string("a button to ") + counter);
        check(visit.go(counter) && fl::same_name(visit.place(), counter), std::string("at ") + counter);
    }
}

// Saved between two missions, on a base where the next one is not offered: M12 shows no way to its offer, so the game
// goes on where the mission begins instead of waiting on the old base for ever.
RE_TEST_DATA(data_story_load_begins_where_the_mission_does) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage fresh(install, texts, kEnglish), loaded(install, texts, kEnglish);
    fresh.begin_mission("M12", nullptr);
    fl::PlayerState player = fresh.player();
    player.mission = "M12";
    player.base = "Li04_06_base";
    loaded.load(player, nullptr);
    check(!fresh.docked().empty() && loaded.docked() == fresh.docked(), "on " + loaded.docked());
    check(loaded.space().sector().system == fresh.space().sector().system, "in " + loaded.space().sector().system);
}

// A save point in another system than the mission's beginning: the player is out there and not on the first base.
RE_TEST_DATA(data_story_load_in_another_system_is_in_space) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState player = voyage.player();
    player.mission = "M12";
    player.resume = "key_to_core";
    player.base = "St02_01_base";
    voyage.load(player, nullptr);
    check(voyage.docked().empty() && !voyage.visit(), "in space, not on " + voyage.docked());
    check(fl::same_name(voyage.space().sector().system, "St02c"), "in " + voyage.space().sector().system);
}
