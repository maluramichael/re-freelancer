// What the story cases add to the story pilot (pilot/): its verdicts become checks, and what only a test may do.
#pragma once
#include <string>
#include <vector>

#include "re/test.h"
#include "story_pilot.h"

// A case that flies one of M03 to M13, or more than two missions. The check builds (tools/check.py, ASan and debug
// heap) do not register it: a single flight takes longer there than the time limit of a case. The stand-in cases run
// the same missions there. ponytail: all or nothing; give a short flight back to the check builds if one is found that
// fits the limit. NOLINTBEGIN(cppcoreguidelines-macro-usage): registers a case like RE_TEST_DATA, no function can do
// that
#ifdef FREELANCER_CHECK_BUILD
#define FL_LONG_FLIGHT(name) [[maybe_unused]] static void name([[maybe_unused]] const std::string& game_dir)
#else
#define FL_LONG_FLIGHT(name) RE_TEST_DATA(name)
#endif
// NOLINTEND(cppcoreguidelines-macro-usage)

namespace fltest {

// Plays until the story has gone on from `mission` and checks that it has succeeded then.
inline void play_through(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission) {
    const Verdict verdict = play_mission(voyage, pilot, mission);
    re::test::check(verdict.ok, verdict.what);
}

// The mission before has succeeded and the story waits for money before `next` (game/story.h, worth_before).
inline bool waits_for(const fl::Voyage& voyage, const std::string& next) {
    const std::vector<std::string>& done = voyage.player().done;
    return current(voyage).empty() && voyage.player().worth_due > 0 && !done.empty() &&
           fl::next_mission(done.back()) == next;
}

// No key and no console kills the player: the hull is gone by hand, the game does the rest.
inline void lose_ship(fl::Voyage& voyage) {
    const fl::Battle& battle = voyage.skirmish().battle();
    const int losses = voyage.losses();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): the battle gives no way to shoot a ship down by hand
    const_cast<fl::Fighter*>(battle.find(voyage.skirmish().player()))->alive = false;
    voyage.advance(fl::kTick * 1.5);
    re::test::check(voyage.losses() == losses + 1, "the ship is lost");
}

// An act as a mission file has it.
inline fl::MissionAct called(fl::MissionActKind kind, const std::vector<std::string>& args) {
    fl::MissionAct act;
    act.kind = kind;
    for (const std::string& arg : args) {
        fl::IniValue value;
        value.text = arg;
        act.args.push_back(value);
    }
    return act;
}

// Where every ship of the mission is, to the metre, after `seconds` with nothing held: the same after two loads of the
// same state if nothing the flight needs was left out of it.
inline std::string places_after(fl::Voyage& voyage, double seconds) {
    voyage.release_all();
    for (int i = 0; i < static_cast<int>(seconds * 10); ++i) voyage.advance(0.1);
    std::string out;
    const auto add = [&](const std::string& name, fl::Vec3 at) {
        out += " " + name + "=" + std::to_string(std::lround(at.x)) + "," + std::to_string(std::lround(at.y)) + "," +
               std::to_string(std::lround(at.z));
    };
    add("Player", voyage.space().ship().position);
    for (const std::string& name : voyage.story()->fleet().names())
        if (const fl::Fighter* ship = voyage.story()->fleet().fighter(name)) add(name, ship->ship.position);
    return out;
}

}  // namespace fltest
