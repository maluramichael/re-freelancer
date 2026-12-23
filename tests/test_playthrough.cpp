// The whole story in one run (docs/durchspielen.md): from "New game" to the success of the last mission, one game, one
// ship, one purse. The plans are those of the missions flown one by one (tests/story_pilot.h).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "core/text.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_market.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;

Autopilot plans_for(const std::string& mission, fl::Voyage& voyage, const fl::Install& install) {
    if (mission == "M01a" || mission == "M01b" || mission == "M02") return fltest::pilot_m01_m02(voyage);
    if (mission == "M03") return fltest::pilot_m03(voyage);
    if (mission == "M04") return fltest::pilot_m04(voyage);
    if (mission == "M05" || mission == "M06" || mission == "M07") return fltest::pilot_m05_m07(voyage, install);
    if (mission == "M08" || mission == "M09" || mission == "M10") return fltest::pilot_m08_m10(voyage);
    return fltest::pilot_m11_m13(voyage);
}

// The next mission is offered where it begins, often some systems away from where the last one ended: the way there
// leads through the jump gates.
void travel_first(Autopilot& pilot, const fl::Install& install) {
    pilot.flight = [&install, plan = pilot.flight](Autopilot& self) {
        const fl::MissionObjective* data = self.story().objective_data();
        const std::string here = self.voyage.space().sector().system;
        if (self.story().objective() == "path" && data && !data->system.empty() && !fl::same_name(data->system, here)) {
            const std::string gate = fltest::gate_towards(install, here, data->system);
            if (!gate.empty()) return self.order_to(gate, fltest::kF3);
        }
        plan(self);
    };
    pilot.room = [plan = pilot.room](const Autopilot& self) {
        const fl::MissionObjective* data = self.story().objective_data();
        const bool elsewhere = self.story().objective() == "path" && data && !data->system.empty() &&
                               !fl::same_name(data->system, self.voyage.space().sector().system);
        return elsewhere ? std::string() : plan(self);
    };
}

std::string setting(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

// Where the state at the start of a mission is kept, for a run that begins there. Such a run is for working on a
// part, it proves nothing about the whole. "" when no folder is set.
std::string state_file(const std::string& mission) {
    const std::string folder = setting("FREELANCER_PLAY_FOLDER");
    return folder.empty() ? "" : folder + "/" + mission + ".fl";
}

void keep_state(const fl::Voyage& voyage, const std::string& mission) {
    if (state_file(mission).empty()) return;
    std::ofstream(state_file(mission)) << (voyage.docked().empty() ? "space" : "base") << "\n"
                                       << fl::player_text(voyage.player());
}

void begin_at(fl::Voyage& voyage, const std::string& mission) {
    std::ifstream file(state_file(mission));
    std::string place;
    re::test::check(static_cast<bool>(std::getline(file, place)), "a kept state for " + mission);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const fl::PlayerState player = fl::parse_player(fl::Bytes(text.begin(), text.end()));
    voyage.set_player(player);
    voyage.begin_mission(mission, nullptr);
    if (place == "space")
        voyage.launch(player.base);
    else if (!fl::same_name(voyage.docked(), player.base))
        voyage.land(player.base);
}

// The three ships of the way, each bought at a counter with the money the player has: before mission 3 from its pay,
// before mission 8 from trade (the original asks for money there too, before it lets the story go on), before mission
// 11 at the Osiris.
void shop_before(const std::string& mission, Autopilot& pilot, const fl::Install& install, const fl::Catalog& catalog) {
    if (mission == "M03")
        re::test::check(fltest::change_ship(pilot, catalog, fltest::kDefender), "the Defender is bought");
    if (mission == "M08")
        re::test::check(fltest::earn(pilot, install, catalog, {fltest::kHawk, fltest::kSidearms, "Ku03_01_base"}),
                        "the ship for the missions 8 to 10 is earned");
    // The offer of mission 11 is made at once, in a room that is left for good with the first step to the counter.
    for (int i = 0; mission == "M11" && i < 6000 && fltest::waiting_triggers(pilot.story()).count("bse_Osiris"); ++i)
        pilot.step();
    if (mission == "M11")
        re::test::check(fltest::change_ship(pilot, catalog, fltest::kAnubisOutfit), "the Anubis is bought");
}

}  // namespace

FL_LONG_FLIGHT(data_playthrough) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    const std::string from = setting("FREELANCER_PLAY_FROM"), to = setting("FREELANCER_PLAY_TO");
    from.empty() ? voyage.begin_mission("M01a", nullptr) : begin_at(voyage, from);
    Autopilot pilot(voyage);
    // A mission that failed or cannot be won any more is not the end for a player: the last saved game is loaded, from
    // the text that is in the file.
    std::string saved;
    int reloads = 0;
    voyage.on_save([&](const fl::PlayerState& player) { saved = fl::player_text(player); });
    pilot.reload = [&] {
        constexpr int kMost = 20;
        if (saved.empty() || ++reloads > kMost) return false;
        std::printf("%6.1f the last saved game is loaded, time %d (mission failed: %d)\n", pilot.time, reloads,
                    voyage.story()->runner().outcome_ids());
        voyage.load(fl::parse_player(fl::Bytes(saved.begin(), saved.end())), nullptr);
        for (int i = 0; i < reloads; ++i) voyage.advance(0.1);  // nobody goes on at the same moment twice
        return true;
    };
    for (std::string mission = fltest::current(voyage); !mission.empty();) {
        const int losses = voyage.losses();
        const double start = pilot.time;
        std::printf("== %s from %s, %d credits, ship %s\n", mission.c_str(), voyage.docked().c_str(),
                    voyage.player().money, voyage.player().ship.c_str());
        pilot.take_plans(plans_for(mission, voyage, install));
        shop_before(mission, pilot, install, catalog);
        pilot.take_plans(plans_for(mission, voyage, install));
        if (voyage.player().rank >= 16) {  // under the fire of capital ships the kits are used early
            pilot.mend_below = 0.85f;
            pilot.mend_pause = 0.2;
        }
        travel_first(pilot, install);
        fltest::play_through(voyage, pilot, mission);
        std::printf("== %s done in %.0f s, ship lost %d times\n", mission.c_str(), pilot.time - start,
                    voyage.losses() - losses);
        const std::string next = fltest::current(voyage);
        if (next == mission) break;
        if (!next.empty()) keep_state(voyage, next);
        if (mission == to) break;
        mission = next;
    }
    std::printf("== the way took %.0f s of game time, %d saved games loaded, %d ships lost\n", pilot.time, reloads,
                voyage.losses());
}
