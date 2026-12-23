// The story missions M03 and M04 played by our autopilot (tests/story_pilot.h), each started directly with
// Voyage::begin_mission or loaded at a save point. The plans of the autopilot are here: they only use the keys, the
// mouse and what the screen offers. Both missions are flown from their first order to success; shorter tests start at
// the save points they have.
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "data/mission.h"

#include "core/text.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/mission.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_test.h"

namespace {

using fltest::Autopilot;
using fltest::kLongest;
using fltest::play_through;
using fltest::waits;
using re::test::check;

// Plays until the mission shows this objective; false if the time is up or the mission ends first.
bool play_until(fl::Voyage& voyage, Autopilot& pilot, const std::string& objective) {
    const double start = pilot.time;
    while (pilot.time - start < kLongest && voyage.story()->runner().outcome() == fl::MissionOutcome::Running &&
           voyage.story()->objective() != objective)
        pilot.step();
    return voyage.story()->objective() == objective;
}

std::string listed(const std::set<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += " " + name;
    return out;
}

}  // namespace

// The three conditions that M04 needs: a ship in a trade lane, the ship that is too far from the player for too long,
// the feeling that a ship has for the player. A text mission of our own, no game data.
RE_TEST(mission_knows_lane_tether_and_vibe) {
    constexpr char kText[] = R"(
[Mission]
reward = 0
[Trigger]
nickname = start
InitState = ACTIVE
Cnd_True = no_params
Act_SetVibe = guard, Player, REP_HOSTILE_THRESHOLD
[Trigger]
nickname = not_in_lane
InitState = ACTIVE
Cnd_InTradelane = false, guard
Act_ActTrig = in_lane
[Trigger]
nickname = in_lane
Cnd_InTradelane = true, guard
Act_ActTrig = tether
[Trigger]
nickname = tether
Cnd_TetherBroke = guard, Player, 1000, 5, 2500
Act_ActTrig = vibe
[Trigger]
nickname = vibe
Cnd_WatchVibe = guard, Player, -0.4
Act_ChangeState = SUCCEED
)";
    struct World : fl::MissionWorld {
        fl::Vec3 guard;
        void spawn(const fl::MissionSpawn&) override {}
        void remove(const std::string&, fl::MissionRemoval) override {}
        void give_orders(const std::string&, const fl::MissionOrderList&) override {}
        void place(const std::string&, const fl::MissionPlace&) override {}
        void set_attitude(const std::string&, const std::string&, float) override {}
        bool position(const std::string& name, fl::Vec3& out) const override {
            out = name == "guard" ? guard : fl::Vec3{};
            return true;
        }
        float health(const std::string&) const override { return 1; }
        void say(const fl::MissionComm&) override {}
        void show_objective(const fl::MissionObjective&, fl::MissionObjectiveShown) override {}
        void permit(const fl::MissionPermit&) override {}
        bool act(const fl::MissionAct&) override { return true; }
    } world;
    const std::string text(kText);
    const fl::Mission mission = fl::parse_mission(fl::parse_ini(fl::Bytes(text.begin(), text.end())));
    check(fl::mission_unhandled(mission).empty(), "the three are known:" + listed(fl::mission_unhandled(mission)));
    fl::MissionRunner runner(mission, world);
    runner.step(0.1);
    runner.step(0.1);
    check(runner.outcome() == fl::MissionOutcome::Running, "the ship is not in a lane yet, and not far away");
    runner.post({fl::MissionEvent::Type::LaneEntered, "guard", "ring1", "ring2"});
    runner.step(0.1);
    runner.step(0.1);
    world.guard = {2000, 0, 0};
    for (int i = 0; i < 30; ++i) runner.step(0.1);
    check(runner.outcome() == fl::MissionOutcome::Running, "three seconds apart are not five");
    for (int i = 0; i < 30; ++i) runner.step(0.1);
    check(runner.outcome() == fl::MissionOutcome::Succeeded, "far away for five seconds, and the vibe was set");
}

RE_TEST_DATA(data_story_m03_and_m04_are_known_to_the_runner) {
    const fl::Install install = fl::open_install(game_dir);
    for (const char* name : {"M03", "M04"}) {
        const fl::Mission mission = fl::load_mission(install, name);
        check(fl::mission_unhandled(mission).empty(),
              std::string(name) + " unhandled:" + listed(fl::mission_unhandled(mission)));
    }
}

FL_LONG_FLIGHT(data_story_m04_flown_from_the_start) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M04", nullptr);
    Autopilot pilot = fltest::pilot_m04(voyage);
    play_through(voyage, pilot, "M04");
    std::printf("M04: ship lost %d times\n", voyage.losses());  // each time back to the save point
}

// From the first order to success, nothing set and nothing given: the bar and the offer, the jump gate, the trade
// lane, the convoy and its pirates, the station, and the battle of the big ships. The player is shot down once at the
// pirates and flies on from the save the game made.
FL_LONG_FLIGHT(data_story_m03_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M03", nullptr);
    Autopilot pilot = fltest::pilot_m03(voyage);
    play_through(voyage, pilot, "M03");
    std::printf("M03: ship lost %d times\n", voyage.losses());  // each time back to the save point
    check(fltest::waits_for(voyage, "M04"), "M04 is next: " + fltest::current(voyage));
}

// Juni follows the first transport and is told to wait before attacking the pirates. The wait runs out for a ship
// that follows too. Here the player stays with the convoy, which the pirates then attack.
FL_LONG_FLIGHT(data_story_m03_escort_opens_fire) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M03", nullptr);
    Autopilot pilot = fltest::pilot_m03(voyage);
    check(play_until(voyage, pilot, "mlog_proceed_to_the_second_buoy"), "with the convoy");
    pilot.flight = [](Autopilot& at) { at.fly_with("transport1"); };
    pilot.flees = nullptr;
    check(play_until(voyage, pilot, "mlog_defend_the_convoy"), "the convoy is under attack");
    bool fires = false;
    for (const double until = pilot.time + 12; pilot.time < until && !fires;) {
        pilot.step();
        const fl::Fighter* juni = pilot.story().fleet().fighter("Juni");
        fires = juni && juni->helm.trigger.fire;
    }
    check(fires, "Juni fires at the pirates");
}

// The player loads the last save point of the mission, the one before the battle at the station, and flies on to the
// end: M04 is next.
RE_TEST_DATA(data_story_m03_goes_on_from_the_last_save) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.resume_mission("M03", "launch_key_save_to_willard_battle", nullptr);
    Autopilot pilot = fltest::pilot_m03(voyage);
    play_through(voyage, pilot, "M03");
    check(fltest::waits_for(voyage, "M04"), "M04 is next: " + fltest::current(voyage));
}

// The offer in the bar of the first base, the start, and the chase that follows. The wings that hunt the player
// kill the ship, the autopilot does not get through (docs/formate.md).
FL_LONG_FLIGHT(data_story_m04_flown_to_the_chase) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M04", nullptr);
    Autopilot pilot = fltest::pilot_m04(voyage);
    check(play_until(voyage, pilot, "nn_launch"), "the offer is accepted");
    check(play_until(voyage, pilot, "nn_tl_to_ft_bush"), "the chase begins");
}

// Loaded at the save point before the attack on the station: the attackers come, the station is hit. The ships
// that are to hit it (the cruisers) are shot down by Juni first, so the story does not go on (docs/formate.md).
FL_LONG_FLIGHT(data_story_m04_flown_from_the_save_to_the_station_attack) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.resume_mission("M04", "key_save_station_attack", nullptr);
    Autopilot pilot = fltest::pilot_m04(voyage);
    while (!waits(pilot, "blow_up_station") && pilot.time < 100) pilot.step();
    check(waits(pilot, "blow_up_station"), "the attack on the station has begun");
}
