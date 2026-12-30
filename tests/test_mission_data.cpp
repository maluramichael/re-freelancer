// The story missions of a real installation: all of them parse, the first two run to their end.
#include <map>
#include <string>

#include "data/install.h"
#include "data/mission.h"
#include "data/universe.h"
#include "game/mission.h"
#include "mission_player.h"
#include "re/test.h"

namespace {

using re::test::check;

constexpr const char* kStory[] = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06",
                                  "M07",  "M08",  "M09", "M10", "M11", "M12", "M13"};

std::string listed(const std::set<std::string>& names) {
    std::string out;
    for (const std::string& name : names) out += " " + name;
    return out;
}

std::map<std::string, fl::Vec3> things_of(const fl::Install& install, const std::string& system) {
    std::map<std::string, fl::Vec3> things;
    for (const fl::SystemObject& object : fl::load_system(install, system).objects)
        things[object.nickname] = object.position;
    return things;
}

// The player begins in space (`base` empty) or on a base and plays until the mission ends.
void run_to_the_end(const fl::Install& install, const std::string& name, const std::string& base) {
    const fl::Mission mission = fl::load_mission(install, name);
    check(fl::mission_unhandled(mission).empty(), name + " unhandled:" + listed(fl::mission_unhandled(mission)));
    fltest::MissionPlayer player(things_of(install, "Li01"), base);
    fl::MissionRunner runner(mission, player);
    player.play(runner);
    std::string waiting;
    for (const fl::MissionTrigger* trigger : runner.waiting()) waiting += " " + trigger->nickname;
    const bool failed = runner.outcome() == fl::MissionOutcome::Failed;
    check(runner.outcome() == fl::MissionOutcome::Succeeded,
          name + " reaches its success" + (failed ? ", it failed" : "") + "; still waiting:" + waiting);
    check(runner.unknown().empty(), name + " unknown while running:" + listed(runner.unknown()));
    check(runner.not_done().empty(), name + " not done:" + listed(runner.not_done()));
    for (const std::string& missing : runner.dangling()) {
        const bool defined = fl::find_named(mission.triggers, missing) != nullptr;
        check(!defined, name + " names a trigger the file does not have: " + missing);
    }
    check(player.spawned() > 20 && player.lines() > 40 && player.objectives() > 5 && player.music() > 0,
          name + ": " + std::to_string(player.spawned()) + " spawns, " + std::to_string(player.lines()) + " lines, " +
              std::to_string(player.objectives()) + " objectives, music " + std::to_string(player.music()));
}

}  // namespace

RE_TEST_DATA(data_story_missions_parse) {
    const fl::Install install = fl::open_install(game_dir);
    long long read = 0;
    for (const char* name : kStory) {
        const fl::Mission mission = fl::load_mission(install, name);
        const bool whole = !mission.triggers.empty() && !mission.ships.empty() && !mission.npcs.empty();
        check(whole, std::string(name) + " has triggers, ships and pilots");
        read += whole;
    }
    check(read == 14, "14 story missions");
    re::test::progress("story_missions_read", read, 14);
}

RE_TEST_DATA(data_mission_m01a_runs_to_its_end) {
    run_to_the_end(fl::open_install(game_dir), "M01a", "");
}

RE_TEST_DATA(data_mission_m01b_runs_to_its_end) {
    run_to_the_end(fl::open_install(game_dir), "M01b", "Li01_02_base");
}

// M02 needs a scan, the player's cargo and other systems that the scripted player does not have; the flight test plays
// it. Here only that the runner knows everything its file uses.
RE_TEST_DATA(data_mission_m02_is_known_to_the_runner) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Mission mission = fl::load_mission(install, "M02");
    check(fl::mission_unhandled(mission).empty(), "M02 unhandled:" + listed(fl::mission_unhandled(mission)));
}
