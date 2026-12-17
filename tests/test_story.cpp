// The first story mission played by our autopilot from "New game" to its success. It gives the orders a player gives:
// keys, and what the screen offers; the fights are flown by the combat autopilot (Skirmish::hunt). It reads the
// objective, the room and the ship; it sets nothing in the game. If the ship is destroyed, the game goes back to the
// mission's save point, as for a player.
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/text.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;

constexpr int kEnter = 0x0D, kF2 = 0x71, kF3 = 0x72, kF4 = 0x73;
constexpr double kLongest = 2400;  // seconds of the game
constexpr float kDanger = 2000;    // an enemy this close is fought

struct Autopilot {
    fl::Voyage& voyage;
    double time = 0;
    double again = 0;  // when an order may be given again
    std::string said;  // the last line of the log

    fl::Story& story() const { return *voyage.story(); }

    float nearest_enemy() const {
        const fl::Battle& battle = voyage.skirmish().battle();
        const int own = voyage.skirmish().player();
        const int enemy = battle.nearest_enemy(own);
        if (!enemy) return 1e9f;
        return fl::length(battle.find(enemy)->ship.position - battle.find(own)->ship.position);
    }

    // Stands in a room: talk to who is there, else walk where the objective says.
    void on_base() {
        const std::string& objective = story().objective();
        std::string wanted = "Bar";
        if (objective == "mlog_equip") wanted = "Equipment";
        if (objective == "mlog_54747" || objective == "mlog_meetking") wanted = "";  // launch
        const std::vector<std::string> buttons = voyage.visit()->buttons();
        for (size_t i = 0; i < buttons.size(); ++i) {
            const bool person = !buttons[i].empty() && buttons[i][0] == '@';
            const bool here = fl::same_name(voyage.visit()->room(), wanted);
            if (person || (!here && fl::same_name(buttons[i], wanted))) {
                voyage.press('1' + static_cast<int>(i));
                return;
            }
        }
    }

    // Chooses a thing of the system with the target key and orders the ship there: F2 flies to it, F3 docks (a ring:
    // takes the lane).
    void order_to(const std::string& nickname, int key) {
        if (voyage.space().current_order() != fl::Order::None || time < again) return;
        const fl::Sector& sector = voyage.space().sector();
        const int wanted = sector.find(nickname);
        for (size_t i = 0; i < sector.things.size() && voyage.space().target() != wanted; ++i) voyage.press('T');
        voyage.release('T');
        voyage.press(key);
        voyage.release(key);
        again = time + 2;
    }

    void fly_with(const std::string& ship) {
        if (fl::same_name(story().formation(), ship) || time < again || !story().fleet().fighter(ship)) return;
        for (size_t i = 0; i < story().fleet().names().size() && !fl::same_name(story().picked(), ship); ++i) {
            voyage.press('Y');
            voyage.release('Y');
        }
        voyage.press(kF4);
        voyage.release(kF4);
        again = time + 2;
    }

    // Repair kit and shield battery, as soon as they are used up well.
    void mend() {
        const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
        if (!own) return;
        if (own->hull < own->spec.hull * 0.5f) voyage.press('G');
        if (own->shield < own->spec.shield.capacity * 0.3f && nearest_enemy() < kDanger) voyage.press('F');
        voyage.release('G');
        voyage.release('F');
    }

    void in_space() {
        mend();
        const std::string& objective = story().objective();
        // Once the objective is to leave, the pirates keep coming: stay with the transport instead of fighting.
        const bool leaving = objective == "mlog_21890" || objective == "mlog_21855";
        const bool fight = !leaving && nearest_enemy() < kDanger;
        voyage.skirmish().hunt(fight);
        if (fight || voyage.space().current_order() == fl::Order::Lane) return;
        if (objective == "mlog_TL1" || objective == "mlog_stop")
            order_to("Li01_Trade_Lane_Ring_146", kF2);
        else if (objective == "mlog_dockTL")
            order_to("Li01_Trade_Lane_Ring_146", kF3);
        else if (objective == "mlog_21870")
            order_to("Li01_02_dock_ring", kF3);
        else if (objective == "mlog_meettransports" || objective == "mlog_21850" || objective == "mlog_21855" ||
                 objective == "mlog_21860" || objective == "mlog_21865" || objective == "mlog_21890")
            fly_with("transport1");
    }

    // With FREELANCER_PICTURES=<folder> what the screen shows now is written there.
    void picture(const std::string& name) const {
        const char* folder = std::getenv("FREELANCER_PICTURES");
        if (!folder) return;
        fl::Scene scene = voyage.show(16.0f / 9);
        fl::TextCache texts([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
        fl::Painter painter(scene, texts, 1280, 720);
        voyage.draw_hud(painter);
        fl::write_bmp(std::string(folder) + "/m01a-" + name + ".bmp", fl::render_software(scene, 1280, 720));
    }

    // One line whenever the objective or the place changes.
    void log() {
        const std::string now = story().objective() + (voyage.docked().empty() ? "" : " on " + voyage.docked()) +
                                (story().formation().empty() ? "" : " with " + story().formation());
        if (now == said) return;
        said = now;
        std::printf("%7.1f %s\n", time, now.c_str());
        std::fflush(stdout);
        picture(story().objective() + (voyage.docked().empty() ? "" : "-base"));
    }

    void step() {
        if (story().paused())
            voyage.press(kEnter);
        else if (voyage.visit())
            on_base();
        else
            in_space();
        voyage.advance(0.1);
        time += 0.1;
        log();
    }
};

std::string waiting(const fl::MissionRunner& runner) {
    std::string out;
    for (const fl::MissionTrigger* trigger : runner.waiting()) out += " " + trigger->nickname;
    return out;
}

}  // namespace

RE_TEST_DATA(data_story_first_mission_flown) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    Autopilot pilot{voyage};
    const fl::MissionRunner& runner = voyage.story()->runner();
    while (pilot.time < kLongest && runner.outcome() == fl::MissionOutcome::Running) pilot.step();
    check(runner.outcome() == fl::MissionOutcome::Succeeded,
          "M01a flown to success; after " + std::to_string(static_cast<int>(pilot.time)) + " s, objective " +
              voyage.story()->objective() + ", waiting:" + waiting(runner));
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "M01a ends docked at the second base: " + voyage.docked());
}

// Saved at the mission's second save point, a new start loads that and the autopilot plays on to the success: the way
// "Load game" goes. The file is read from its text, as the front end reads it.
// ponytail: the second one, because the fight after the first is not won by the autopilot from a save (the ships of
// the save are made anew there, not the ones that the fight began with).
RE_TEST_DATA(data_story_goes_on_from_a_save_point) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    std::string saved;
    {
        fl::Voyage voyage(install, texts, kGerman);
        std::set<std::string> points;
        voyage.on_save([&](const fl::PlayerState& player) {
            if (player.resume.empty()) return;
            points.insert(player.resume);
            if (points.size() == 2) saved = fl::player_text(player);
        });
        voyage.begin_mission("M01a", nullptr);
        Autopilot pilot{voyage};
        while (pilot.time < kLongest && saved.empty() &&
               voyage.story()->runner().outcome() == fl::MissionOutcome::Running)
            pilot.step();
        check(!saved.empty(), "the mission saves at its second save point");
    }
    const fl::PlayerState player = fl::parse_player(fl::Bytes(saved.begin(), saved.end()));
    check(player.mission == "M01a" && !player.resume.empty() && player.done.empty(), "a mission under way: " + saved);

    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState last;
    voyage.on_save([&](const fl::PlayerState& state) { last = state; });
    voyage.set_player(player);
    voyage.resume_mission(player.mission, player.resume, nullptr);
    check(voyage.story() && voyage.story()->saved() == player.resume, "the mission waits at its save point");
    Autopilot pilot{voyage};
    const fl::MissionRunner& runner = voyage.story()->runner();
    while (pilot.time < kLongest && runner.outcome() == fl::MissionOutcome::Running) pilot.step();
    check(runner.outcome() == fl::MissionOutcome::Succeeded, "M01a flown on from the save to success; objective " +
                                                                 voyage.story()->objective() +
                                                                 ", waiting:" + waiting(runner));
    check(fl::same_name(voyage.docked(), "Li01_02_Base"), "docked at the second base: " + voyage.docked());
    check(last.done == std::vector<std::string>{"M01a"} && last.mission.empty() && last.resume.empty(),
          "the save now says the mission is done");
}
