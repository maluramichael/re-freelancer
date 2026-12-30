// On a planet the player's ship comes down on its pad after docking and takes off again before the launch, in scripts
// the room names.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "core/bmp.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/room.h"
#include "data/ships.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/own_ship.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr double kStep = 1.0 / 60;
constexpr const char* kManhattan = "Li01_01_Base";
constexpr const char* kStation = "Li01_08_Base";

fl::Vec3 place_of(const fl::Mat4& at) {
    return {at.m[0][3], at.m[1][3], at.m[2][3]};
}

void picture(fl::Voyage& voyage, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/landing-" + name + ".bmp",
                      fl::render_software(voyage.show(kWide), 1280, 720));
}

struct Game {
    static constexpr bool kGerman = false;
    fl::Install install;
    fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage{install, texts, kGerman};

    explicit Game(const std::string& folder) : install(fl::open_install(folder)) {
        voyage.show_films(true);
        fl::PlayerState player = voyage.player();
        player.equipment = fl::load_mounted(install, "msn_playerloadout");  // without an engine nothing glows
        voyage.set_player(player);
    }

    // Takes off from that base and flies back to it. The tick in which it docks is the last.
    void dock(const std::string& base) {
        voyage.launch(base);
        voyage.fly_to(base);
        for (int i = 0; i < 60 * 300 && voyage.docked().empty(); ++i) voyage.advance(kStep);
        check(fl::same_name(voyage.docked(), base), "not docked at " + base);
    }

    // Until what plays is over; the seconds it took.
    double watch(const std::string& pictures) {
        const fl::SceneView* film = voyage.film();
        double time = 0;
        for (int i = 0; i < 60 * 60 && film && voyage.film() == film; ++i, time += kStep) {
            if (i % 60 == 0) picture(voyage, pictures + std::to_string(i / 60));
            voyage.advance(kStep);
        }
        return time;
    }

    void wait(double seconds) {
        for (int i = 0; i < seconds * 60; ++i) voyage.advance(kStep);
    }

    bool plays(fl::Visit::Play what) {
        const fl::SceneView* film = voyage.film();
        return film && film->has_ship() && voyage.visit()->plays() == what;
    }
};

// All of them name scripts that can be read, take the ship along and come to their end; the landing ends on the pad.
void check_scripts(const std::string& folder, std::string fl::Room::* which) {
    const fl::Install install = fl::open_install(folder);
    const std::shared_ptr<const fl::OwnShip> ship =
        fl::own_ship(std::shared_ptr<const fl::Asset>(fl::load_ship_asset(fl::find_ship(install, "li_elite"))));
    size_t rooms = 0;
    float farthest = 0;
    std::string wrong;
    for (const auto& base : fl::load_bases(install)) {
        const fl::BaseRooms known = fl::load_base_rooms(install, base.first);
        for (const fl::Room& room : known.rooms) {
            if ((room.*which).empty()) continue;
            ++rooms;
            const fl::Stage stage = fl::load_stage(install, room);
            fl::RoomEntrance scene(install, stage, room.*which, ship);
            const bool takes_ship = scene.film()->has_ship();
            fl::Mat4 last;
            while (scene.film()) {
                last = scene.film()->ship_place();
                scene.step(0, 0);
            }
            const float off = fl::length(place_of(last) - place_of(stage.markers.at(room.ship_place)));
            farthest = std::max(farthest, off);
            const bool arrives = off < 1;
            // A dealer's carts would have to wait for the landing.
            if (!takes_ship || !fl::same_name(room.nickname, known.start) || !room.entrance.empty() ||
                arrives != (which == &fl::Room::landing))
                wrong += " " + base.first + "/" + room.nickname;
        }
    }
    std::printf("     %zu rooms, at most %.2f m off the pad at the end\n", rooms, farthest);
    check(rooms == 29, "rooms with such a script: " + std::to_string(rooms));
    check(wrong.empty(), "wrong in:" + wrong);
}

}  // namespace

RE_TEST_DATA(data_landing_plays_the_scripts_of_manhattan) {
    Game game(game_dir);
    fl::Voyage& voyage = game.voyage;
    game.dock(kManhattan);
    check(game.plays(fl::Visit::Play::Landing), "the ship does not come down");
    if (!voyage.film()) return;
    const fl::Vec3 high = place_of(voyage.film()->ship_place());
    const double length = voyage.film()->run().script().length;
    const double took = game.watch("down-");
    check(took > 3 && took > length - 0.2 && took < length + 0.2,
          "down after " + std::to_string(took) + " s of " + std::to_string(length));
    const fl::Vec3 berth = place_of(voyage.visit()->stage().markers.at(voyage.visit()->room_data()->ship_place));
    std::printf("     comes down %.1f m in %.1f s\n", high.y - berth.y, took);
    check(high.y - berth.y > 5, "it does not come from above");
    game.wait(1);
    check(!voyage.film() && !voyage.docked().empty(), "it plays once");

    voyage.press(re::kVkReturn);  // the button to launch is the first
    check(game.plays(fl::Visit::Play::Launch) && !voyage.docked().empty(), "the ship does not take off");
    if (!voyage.film()) return;
    const double off = game.watch("up-");
    std::printf("     takes off in %.1f s\n", off);
    check(off > 2 && voyage.docked().empty() && voyage.space().launching_or_docking(), "not launched after it");
}

RE_TEST_DATA(data_landing_and_launching_are_skipped_by_a_key) {
    Game game(game_dir);
    fl::Voyage& voyage = game.voyage;
    game.dock(kManhattan);
    voyage.press(' ');
    check(voyage.film() != nullptr, "a key still held from the flight does not end it");
    game.wait(1);
    voyage.press(' ');
    check(!voyage.film() && !voyage.docked().empty(), "a key ends the landing");
    voyage.press(re::kVkReturn);
    check(game.plays(fl::Visit::Play::Launch), "the ship does not take off");
    game.wait(1);
    check(voyage.cancel() && voyage.docked().empty(), "Escape ends it, and the ship is in space");
}

RE_TEST_DATA(data_landing_without_a_script_goes_on_at_once) {
    Game game(game_dir);
    fl::Voyage& voyage = game.voyage;
    game.dock(kStation);
    check(voyage.visit() && voyage.visit()->room_data()->landing.empty(), "the station has a landing script");
    check(!voyage.film(), "something plays on the station");
    voyage.press(re::kVkReturn);
    check(voyage.docked().empty(), "the launch waits");

    voyage.land(kManhattan);  // put there: a new game, a save
    game.wait(0.1);
    check(!voyage.film(), "it lands without having flown");
    voyage.enter_room("Bar");
    voyage.press(re::kVkReturn);
    check(voyage.docked().empty(), "from the bar one launches at once");
}

// Neither with the films off nor for the story pilot does a landing or a launch take longer.
RE_TEST_DATA(data_landing_is_left_out_where_nobody_watches) {
    for (const bool pilot : {false, true}) {
        Game game(game_dir);
        fl::Voyage& voyage = game.voyage;
        voyage.show_films(pilot);
        if (pilot) voyage.fly_through_cameras();
        game.dock(kManhattan);
        check(voyage.visit() && !voyage.film() && !voyage.visit()->entrance(), "a landing plays");
        voyage.press(re::kVkReturn);
        check(voyage.docked().empty(), "the launch waits");
    }
}

RE_TEST_DATA(data_landing_script_of_every_base) {
    check_scripts(game_dir, &fl::Room::landing);
}

RE_TEST_DATA(data_launching_script_of_every_base) {
    check_scripts(game_dir, &fl::Room::launching);
}
