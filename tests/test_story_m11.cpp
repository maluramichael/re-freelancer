// M11 to M13, the end of the story: first through the stand-in (tests/mission_player.h), then flown by the autopilot.
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/text.h"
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

using fltest::Autopilot;
using fltest::lose_ship;
using fltest::ships_of;
using fltest::waiting_triggers;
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

// The starter ship dies in these fights: the pilot first buys the Anubis, as the guides advise a player to do after M10
// (docs/loesungsweg.md), and uses its kits early.
void fly_mission(const std::string& game_dir, const char* name) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    fltest::buy_ship(install, texts, voyage, fltest::kAnubis);
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = fltest::pilot_m11_m13(voyage);
    pilot.mend_below = 0.85f;
    pilot.mend_pause = 0.2;
    fltest::play_through(voyage, pilot, name);
}

}  // namespace

// Lost after M12's save point, the game is back where it saved: the same triggers wait and the same ships are there,
// not only the trigger the save names. From there the mission is still flown to its success.
FL_LONG_FLIGHT(data_story_m12_lost_after_its_save_point) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    fltest::buy_ship(install, texts, voyage, fltest::kAnubis);
    voyage.begin_mission("M12", nullptr);
    Autopilot pilot = fltest::pilot_m11_m13(voyage);
    pilot.mend_below = 0.85f;
    pilot.mend_pause = 0.2;
    fl::PlayerState file;
    voyage.on_save([&](const fl::PlayerState& state) {
        if (!state.resume.empty()) file = state;
    });
    while (pilot.time < fltest::kLongest && voyage.story()->saved().empty() &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running)
        pilot.step();
    check(voyage.story()->kept(), "M12 saves");
    const std::set<std::string> waiting = waiting_triggers(*voyage.story());
    const std::set<std::string> ships = ships_of(*voyage.story());
    const std::string system = voyage.space().sector().system, docked = voyage.docked();
    const double saved_at = pilot.time;
    {  // quit here and load the file: the same mission again, far more than the trigger it saved at
        const std::string text = fl::player_text(file);
        const fl::PlayerState loaded = fl::parse_player(fl::Bytes(text.begin(), text.end()));
        fl::Voyage again(install, texts, kGerman);
        again.set_player(loaded);
        again.resume_mission(loaded.mission, loaded.resume, nullptr, loaded.state);
        check(again.story()->kept() && waiting_triggers(*again.story()) == waiting,
              "loaded, waiting:" + listed(waiting_triggers(*again.story())) + " instead of" + listed(waiting));
        check(ships_of(*again.story()) == ships,
              "loaded, the ships:" + listed(ships_of(*again.story())) + " instead of" + listed(ships));
        check(again.space().sector().system == system && again.docked() == docked, "loaded where it saved");
    }
    voyage.on_save({});
    while (pilot.time - saved_at < 120 && waiting_triggers(*voyage.story()) == waiting) pilot.step();
    check(waiting_triggers(*voyage.story()) != waiting, "the mission goes on after the save");
    while (voyage.story()->paused()) voyage.press(fltest::kEnter);
    check(voyage.docked().empty(), "in space when lost");
    lose_ship(voyage);
    check(waiting_triggers(*voyage.story()) == waiting,
          "waiting as when it saved:" + listed(waiting_triggers(*voyage.story())) + " instead of" + listed(waiting));
    check(ships_of(*voyage.story()) == ships,
          "the ships of the save:" + listed(ships_of(*voyage.story())) + " instead of" + listed(ships));
    check(voyage.space().sector().system == system && voyage.docked() == docked, "where it saved");
    // Lost again in another system (the way out of the lair): the flight goes back there as well.
    while (pilot.time < fltest::kLongest && voyage.space().sector().system == system &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running)
        pilot.step();
    check(voyage.space().sector().system != system, "on into another system");
    while (voyage.story()->paused()) voyage.press(fltest::kEnter);
    lose_ship(voyage);
    check(voyage.space().sector().system == system && waiting_triggers(*voyage.story()) == waiting,
          "back to the save from another system");
    fltest::play_through(voyage, pilot, "M12");
}

RE_TEST_DATA(data_mission_m11_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M11", "Li04_06_base", {"Li04", "Li01", "Li05"});
}

RE_TEST_DATA(data_mission_m12_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M12", "Li01_15_base", {"Li01", "St01", "St02", "St02c"});
}

RE_TEST_DATA(data_mission_m13_runs_to_its_end) {
    stand_in(fl::open_install(game_dir), "M13", "St01_01_base", {"St01", "St03", "St03b"});
}

FL_LONG_FLIGHT(data_story_m11_flown) {
    fly_mission(game_dir, "M11");
}

FL_LONG_FLIGHT(data_story_m12_flown) {
    fly_mission(game_dir, "M12");
}

FL_LONG_FLIGHT(data_story_m13_flown) {
    fly_mission(game_dir, "M13");
}
