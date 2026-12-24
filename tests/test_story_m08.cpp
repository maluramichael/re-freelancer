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
#include "story_test.h"

namespace {

// M09 shows an objective its file does not define (the file is as it is; the screen shows nothing then).
std::string unexpected(const std::set<std::string>& unknown) {
    std::string out;
    for (const std::string& word : unknown)
        if (word != "objective mlog_dock_with_base") out += " " + word;
    return out;
}

using fltest::Autopilot;
using fltest::play_through;

void fly_mission(const std::string& game_dir, const char* name) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    // The Hawk for all three, as the whole campaign does: with the starting ship the armoured platforms of M08 outlast
    // the friends who are to be saved.
    fltest::buy_ship(install, texts, voyage, fltest::kHawkShip);
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = fltest::pilot_m08_m10(voyage);
    pilot.pictures = name;
    // under the fire of capital ships and three fighters at once the kits are used early
    pilot.mend_below = 0.85f;
    pilot.mend_pause = 0.2;
    fltest::books().not_done.clear();
    fltest::books().unknown.clear();
    play_through(voyage, pilot, name);  // the story goes on at once, so the books are kept while it runs
    std::string left;
    for (const std::string& act : fltest::books().not_done) left += " " + act;
    std::printf("%s not done:%s\n", name, left.c_str());
    re::test::check(unexpected(fltest::books().unknown).empty(),
                    std::string(name) + " unknown while running:" + unexpected(fltest::books().unknown));
}

}  // namespace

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
