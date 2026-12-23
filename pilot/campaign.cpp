#include "campaign.h"

#include <cstdio>

#include "core/text.h"
#include "data/dealer.h"
#include "data/save.h"
#include "story_market.h"

namespace fltest {
namespace {

Autopilot plans_for(const std::string& mission, fl::Voyage& voyage, const fl::Install& install) {
    if (mission == "M01a" || mission == "M01b" || mission == "M02") return pilot_m01_m02(voyage);
    if (mission == "M03") return pilot_m03(voyage);
    if (mission == "M04") return pilot_m04(voyage);
    if (mission == "M05" || mission == "M06" || mission == "M07") return pilot_m05_m07(voyage, install);
    if (mission == "M08" || mission == "M09" || mission == "M10") return pilot_m08_m10(voyage);
    return pilot_m11_m13(voyage);
}

// The next mission is offered where it begins, often some systems away from where the last one ended: the way there
// leads through the jump gates.
void travel_first(Autopilot& pilot, const fl::Install& install) {
    pilot.flight = [&install, plan = pilot.flight](Autopilot& self) {
        const fl::MissionObjective* data = self.story().objective_data();
        const std::string here = self.voyage.space().sector().system;
        if (self.story().objective() == "path" && data && !data->system.empty() && !fl::same_name(data->system, here)) {
            const std::string gate = gate_towards(install, here, data->system);
            if (!gate.empty()) return self.order_to(gate, kF3);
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

// Stays put until the offer is made and over, with films on the scenes around it too: they begin a tick after the
// mission calls them and carry the player on only at their end.
void take_offer(Autopilot& pilot) {
    pilot.room = [](const Autopilot&) { return std::string("~"); };
    for (int i = 0, quiet = 0; i < 6000 && quiet < 10; ++i) {
        const bool busy =
            waiting_triggers(pilot.story()).count("bse_Osiris") > 0 || pilot.story().film() || pilot.story().paused();
        quiet = busy ? 0 : quiet + 1;
        pilot.step();
    }
}

// The three ships of the way, each bought at a counter with the money the player has: before mission 3 from its pay,
// before mission 8 from trade (the original asks for money there too, before it lets the story go on), before mission
// 11 at the Osiris. "" or what did not work out.
std::string shop_before(const std::string& mission, Autopilot& pilot, const fl::Install& install,
                        const fl::Catalog& catalog) {
    if (mission == "M03" && !change_ship(pilot, catalog, kDefender)) return "the Defender is not bought";
    if (mission == "M08" && !earn(pilot, install, catalog, {kHawk, kSidearms, "Ku03_01_base"}))
        return "the ship for the missions 8 to 10 is not earned";
    // The offer of mission 11 is made at once, in a room that is left for good with the first step to the counter.
    if (mission == "M11") take_offer(pilot);
    if (mission == "M11" && !change_ship(pilot, catalog, kAnubisOutfit)) return "the Anubis is not bought";
    return "";
}

// One mission with its plans, and what has to be bought before it.
Verdict fly_one(const std::string& mission, Autopilot& pilot, const fl::Install& install, const fl::Catalog& catalog) {
    fl::Voyage& voyage = pilot.voyage;
    const int losses = voyage.losses();
    const double start = pilot.time;
    std::printf("== %s from %s, %d credits, ship %s\n", mission.c_str(), voyage.docked().c_str(), voyage.player().money,
                voyage.player().ship.c_str());
    pilot.take_plans(plans_for(mission, voyage, install));
    const std::string missing = shop_before(mission, pilot, install, catalog);
    pilot.take_plans(plans_for(mission, voyage, install));
    if (voyage.player().rank >= 16) {  // under the fire of capital ships the kits are used early
        pilot.mend_below = 0.85f;
        pilot.mend_pause = 0.2;
    }
    travel_first(pilot, install);
    const Verdict verdict =
        missing.empty() ? play_mission(voyage, pilot, mission) : Verdict{false, mission + ": " + missing};
    std::printf("== %s done in %.0f s, ship lost %d times\n", mission.c_str(), pilot.time - start,
                voyage.losses() - losses);
    return verdict;
}

// A mission that failed or cannot be won any more is not the end for a player: the last saved game is loaded, from the
// text that is in the file.
struct SavedGame {
    std::string text;
    int reloads = 0;

    // Keeps what the voyage saves and lets the pilot load it. It must outlive the pilot's run.
    void follow(Autopilot& pilot) {
        pilot.voyage.on_save([this](const fl::PlayerState& player) { text = fl::player_text(player); });
        pilot.reload = [this, &pilot] {
            constexpr int kMost = 20;
            if (text.empty() || ++reloads > kMost) return false;
            std::printf("%6.1f the last saved game is loaded, time %d (mission failed: %d)\n", pilot.time, reloads,
                        pilot.voyage.story()->runner().outcome_ids());
            pilot.voyage.load(fl::parse_player(fl::Bytes(text.begin(), text.end())), nullptr);
            for (int i = 0; i < reloads; ++i) pilot.voyage.advance(0.1);  // nobody goes on at the same moment twice
            return true;
        };
    }
};

}  // namespace

bool play_story(const fl::Install& install, Autopilot& pilot, const std::string& last,
                const std::function<void(const std::string& mission, const Verdict& verdict)>& done) {
    fl::Voyage& voyage = pilot.voyage;
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    SavedGame game;
    game.follow(pilot);
    bool ok = true;
    for (std::string mission = current(voyage); !mission.empty();) {
        Verdict verdict = fly_one(mission, pilot, install, catalog);
        if (verdict.ok && mission != last && voyage.player().worth_due > 0 && !earn_the_next(pilot, install))
            verdict = {false, mission + ": the money for the next mission is not earned"};
        ok = ok && verdict.ok;
        done(mission, verdict);
        const std::string next = current(voyage);
        if (next == mission || next.empty() || mission == last) break;
        mission = next;
    }
    std::printf("== the way took %.0f s of game time, %d saved games loaded, %d ships lost\n", pilot.time, game.reloads,
                voyage.losses());
    pilot.reload = nullptr;
    voyage.on_save({});
    return ok;
}

}  // namespace fltest
