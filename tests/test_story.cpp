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
#include "re/vk.h"
#include "story_test.h"

namespace {

using fltest::Autopilot;
using fltest::current;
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

}  // namespace

RE_TEST_DATA(data_story_first_mission_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot = fltest::pilot_m01_m02(voyage);
    play_through(voyage, pilot, "M01a");
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "M01a ends docked at the second base: " + voyage.docked());
    check(current(voyage) == "M01b", "M01b follows: " + current(voyage));
    // 500 of a new game and the reward of the [Mission] section.
    check(without_bonus(voyage) == 500 + 2000, "pay of M01a: " + std::to_string(voyage.player().money));
}

// M02 is not offered at once: the pilot earns what it asks for with jobs from the board, and then it begins.
FL_LONG_FLIGHT(data_story_second_and_third_mission_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot = fltest::pilot_m01_m02(voyage);
    play_through(voyage, pilot, "M01a");
    play_through(voyage, pilot, "M01b");
    // M01a as above and 3500 from M01b: the reward of M01a is paid once.
    check(without_bonus(voyage) + pilot.restock_cost == 2500 + 3500,
          "money before M02: " + std::to_string(voyage.player().money));
    check(fltest::waits_for(voyage, "M02") && voyage.player().rank == 2, "free flight before M02");
    check(voyage.player().worth_due == voyage.worth() + 3500, "3500 more are asked for");
    check(fltest::earn_the_next(pilot, install) && current(voyage) == "M02", "jobs, then M02: " + current(voyage));
    check(voyage.player().worth_due == 0 && voyage.player().rank == 3 && voyage.job() == nullptr, "nothing waits");
    const int before = voyage.player().money + pilot.restock_cost;  // the pilot buys kits on the way
    play_through(voyage, pilot, "M02");
    check(voyage.player().money + pilot.restock_cost == before + 5000,
          "pay of M02: " + std::to_string(voyage.player().money));
    check(fltest::waits_for(voyage, "M03"), "free flight before M03");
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
    Autopilot pilot = fltest::pilot_m01_m02(voyage);
    const auto spawns = [&] {
        while (pilot.time < kLongest && ships_of(*voyage.story()) == ships && voyage.story()->saved().empty())
            pilot.step();
        check(voyage.story()->saved().empty() && ships_of(*voyage.story()) != ships,
              "ships come before the first save point");
    };
    spawns();
    while (voyage.story()->paused()) voyage.press(re::kVkReturn);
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
    Autopilot pilot = fltest::pilot_m01_m02(voyage);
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
    Autopilot pilot = fltest::pilot_m01_m02(voyage);
    play_through(voyage, pilot, "M01a");  // the story goes on at once, so nothing may keep a reference into it
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "docked at the second base: " + voyage.docked());
    check(last.done == std::vector<std::string>{"M01a"} && last.mission == "M01b" && last.resume.empty(),
          "the save now says the mission is done and the next one under way");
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
    // content.dll 0x06ea5e10: what is asked for before a mission.
    check(fl::worth_before("M01b") == 0 && fl::worth_before("m02") == 3500 && fl::worth_before("M07") == 0 &&
              fl::worth_before("M09") == 30000 && fl::worth_before("M10") == 0 && fl::worth_before("") == 0,
          "money between the missions");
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
