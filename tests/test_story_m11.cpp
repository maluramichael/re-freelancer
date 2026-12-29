// M11 to M13, the end of the story: first through the stand-in (tests/mission_player.h), then flown by the autopilot.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/archive.h"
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
#include "re/vk.h"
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

// The waiting triggers without M12's countdown, which a load of the save at the core stops.
std::set<std::string> without_countdown(const std::set<std::string>& waiting) {
    std::set<std::string> out;
    for (const std::string& name : waiting)
        if (name.rfind("countdown_to_jump_hole", 0) != 0) out.insert(name);
    return out;
}

bool waits(const fl::MissionRunner& runner, const std::string& name) {
    const std::vector<const fl::MissionTrigger*> waiting = runner.waiting();
    return std::any_of(waiting.begin(), waiting.end(),
                       [&](const fl::MissionTrigger* each) { return each->nickname == name; });
}

// What `from` keeps at a save, read back into `to`.
void copy_state(fl::MissionRunner& from, fl::MissionRunner& to) {
    fl::Archive out;
    from.io(out);
    fl::Archive in(fl::ByteView{out.bytes().data(), out.bytes().size()});
    to.io(in);
}

// The starter ship dies in these fights: the pilot first buys the Anubis, as the guides advise a player to do after M10
// (docs/loesungsweg.md), and uses its kits early. Whether M12's lair is left in time is a matter of seconds: as in the
// whole run, the pilot then loads the save of the launch and flies again.
void fly_mission(const std::string& game_dir, const char* name) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    fltest::buy_ship(install, texts, voyage, fl::kAnubis);
    voyage.begin_mission(name, nullptr);
    Autopilot pilot = fltest::pilot_m11_m13(voyage);
    pilot.mend_below = 0.85f;
    pilot.mend_pause = 0.2;
    fltest::SavedGame saved;
    saved.follow(pilot);
    fltest::play_through(voyage, pilot, name);
    voyage.on_save({});
}

}  // namespace

// Saved at the core with 60 s of the countdown left, too little for the way out: loaded at that save point the
// countdown is gone, as in the original, and the mission can be won.
RE_TEST_DATA(data_story_m12_save_with_a_minute_left_can_be_won) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Mission mission = fl::load_mission(install, "M12");
    fltest::MissionPlayer player(things_of(install, {"Li01", "St01", "St02", "St02c"}), "");
    fl::MissionRunner runner(mission, player);
    check(runner.resume("spe_St02_01"), "into the lair");  // arms the countdown
    runner.post({fl::MissionEvent::Type::SpaceEnter, "", "", ""});
    runner.step(0.1);
    const std::string last_minute = "countdown_to_jump_hole_1_min_left";
    for (int i = 0; i < 20 && !waits(runner, last_minute); ++i) runner.step(60);
    check(waits(runner, last_minute), "30 and 30 s left");

    fl::MissionRunner as_before(mission, player), loaded(mission, player);
    copy_state(runner, as_before);
    for (int i = 0; i < 4; ++i) as_before.step(30);
    check(as_before.outcome() == fl::MissionOutcome::Failed, "with the countdown the lair collapses");

    copy_state(runner, loaded);
    loaded.reset_countdowns("key_to_core");
    for (int i = 0; i < 40; ++i) loaded.step(30);
    check(loaded.outcome() == fl::MissionOutcome::Running && !waits(loaded, last_minute), "no countdown");
    player.play(loaded);
    check(loaded.outcome() == fl::MissionOutcome::Succeeded, "won from there");
}

// Lost after M12's save point, the game is back where it saved: the same triggers wait, but for the countdown, and the
// same ships are there, not only the trigger the save names. From there the mission is still flown to its success.
FL_LONG_FLIGHT(data_story_m12_lost_after_its_save_point) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    fltest::buy_ship(install, texts, voyage, fl::kAnubis);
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
    const std::set<std::string> at_save = waiting_triggers(*voyage.story());
    const std::set<std::string> waiting = without_countdown(at_save);
    check(waiting != at_save, "the countdown runs when it saves");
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
    while (pilot.time - saved_at < 120 && without_countdown(waiting_triggers(*voyage.story())) == waiting) pilot.step();
    check(without_countdown(waiting_triggers(*voyage.story())) != waiting, "the mission goes on after the save");
    while (voyage.story()->paused()) voyage.press(re::kVkReturn);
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
    while (voyage.story()->paused()) voyage.press(re::kVkReturn);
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

// The original creates a mission solar where the player is, whatever system its [MsnSolar] says (content.dll
// 0x06f169a0): the platform of Li05 that M11 spawns while the player flees New York stands there.
RE_TEST_DATA(data_story_m11_solar_of_another_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.resume_mission("M11", "ny2_init", nullptr);
    check(fl::same_name(voyage.space().sector().system, "Li01"), "the player is in New York");
    voyage.advance(1);  // the trigger waits for the first step
    fl::Vec3 at;
    check(voyage.story()->position("hostile_plat1", at), "the platform of [MsnSolar] system = Li05 is there");
    check(at.x == 80070 && at.z == 12812, "at the place its section gives");
}
