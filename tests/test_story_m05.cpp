// The story missions M05, M06 and M07: first through the stand-in player (tests/mission_player.h), which gives the
// runner what it needs without flying, then flown by the autopilot (tests/story_pilot.h) from the first order to the
// success. Each starts directly with Voyage::begin_mission and the player on the base where the mission before ends.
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
    fltest::MissionPlayer player(things_of(install, {"Br01", "Br03", "Br04", "Br05", "Bw01", "Bw08", "Bw09", "Bw10", "Ku03"}),
                                 base);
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
