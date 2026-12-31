// What a room plays as the player comes in: at an equipment dealer the ship floats in and carts bring goods, which
// stay.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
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
#include "game/room_view.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr double kStep = 1.0 / 60;
constexpr const char* kBase = "Li01_01_Base";

void picture(const fl::Scene& scene, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/entrance-" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// Draws of a scene that belong to the ship. The light makes vertices of its own, the indices stay those of the model.
size_t draws_of(const fl::Scene& scene, const fl::Asset& ship) {
    size_t count = 0;
    for (const auto& mesh : ship.model.meshes)
        for (const fl::Draw& draw : scene.draws)
            count += !mesh.second.indices.empty() && draw.indices >= mesh.second.indices.data() &&
                     draw.indices < mesh.second.indices.data() + mesh.second.indices.size();
    return count;
}

enum class Films { Shown, PassedOver };
constexpr bool kGerman = false;

struct Game {
    fl::Install install;
    fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage{install, texts, kGerman};

    Game(const std::string& folder, Films films) : install(fl::open_install(folder)) {
        voyage.show_films(films == Films::Shown);
    }

    fl::RoomEntrance* enter() {
        voyage.land(kBase);
        voyage.enter_room("Equipment");
        voyage.advance(kStep * 2);
        return voyage.visit()->entrance();
    }

    // Until the scene is over; the seconds it took.
    double watch(const std::string& pictures) {
        double time = 0;
        for (int i = 0; i < 60 * 30 && voyage.film(); ++i, time += kStep) {
            if (i % 60 == 0) picture(voyage.show(kWide), pictures + std::to_string(i / 60));
            voyage.advance(kStep);
        }
        return time;
    }
};
}  // namespace

RE_TEST_DATA(data_room_and_film_keep_their_own_camera_lenses) {
    Game game(game_dir, Films::Shown);
    const fl::BaseRooms rooms = fl::load_base_rooms(game.install, kBase);
    const fl::Room* city = rooms.room("Cityscape");
    check(city != nullptr, "Manhattan city");
    if (!city) return;
    fl::RoomView view(game.install, *city);
    const fl::Mat4 standard = view.scene(4.0f / 3).projection;
    const fl::Mat4 wide = view.scene(kWide).projection;
    const float focal_height = (4.0f / 3) / std::tan(29.5f * 3.14159265f / 180);
    check(std::abs(standard.m[1][1] - focal_height) < 0.001f, "the set lens defines the city view");
    check(wide.m[1][1] == standard.m[1][1] && wide.m[0][0] < standard.m[0][0], "wider rooms keep their height");
    check(view.stage().camera.far_plane > 7000, "the room draws the sky beyond the set camera's far plane");

    game.enter();
    fl::SceneView* film = game.voyage.film();
    check(film && film->run().camera(), "the equipment entrance has its own camera");
    if (!film || !film->run().camera()) return;
    const auto& lens = film->run().lens();
    const float focal_width = 1 / std::tan(lens.half_width_degrees * 3.14159265f / 180);
    const fl::Mat4 film_projection = game.voyage.show(kWide).projection;
    check(std::abs(film_projection.m[0][0] - focal_width * std::min(kWide, lens.aspect) / kWide) < 0.001f,
          "the film uses its own horizontal half angle and aspect");
}

RE_TEST_DATA(data_room_entrance_brings_the_goods_and_leaves_them) {
    Game game(game_dir, Films::Shown);
    fl::Voyage& voyage = game.voyage;
    fl::RoomEntrance* entrance = game.enter();
    check(entrance && voyage.film() == entrance->film() && voyage.film(), "nothing plays at the dealer");
    if (!entrance || !voyage.film()) return;
    check(voyage.film()->has_ship(), "the ship does not come in");
    const double length = voyage.film()->run().script().length;
    const double took = game.watch("plays-");
    check(!voyage.film() && took > 5 && took > length - 0.2 && took < length + 0.2,
          "over after " + std::to_string(took) + " s of " + std::to_string(length));

    const fl::Asset& ship = *voyage.visit()->ship()->asset;
    const fl::Scene with = voyage.show(kWide);
    picture(with, "after");
    const size_t shown = draws_of(with, ship), all = with.draws.size();
    fl::RoomView bare(game.install, *voyage.visit()->room_data(), {});
    bare.set_ship(voyage.visit()->ship());
    check(shown > 0 && shown == draws_of(bare.scene(kWide), ship), "the ship is there " + std::to_string(shown));
    fl::Scene goods;
    entrance->add(goods);
    check(goods.draws.size() > 10 && all > goods.draws.size(), "goods left: " + std::to_string(goods.draws.size()));

    voyage.advance(1);
    check(voyage.visit()->entrance() == entrance && !voyage.film(), "it plays again in the same room");
    voyage.enter_room("Bar");
    check(!voyage.visit()->entrance(), "the goods came along to the bar");
    voyage.enter_room("Equipment");
    voyage.advance(kStep * 2);
    check(voyage.film() != nullptr, "it plays on every visit");
}

RE_TEST_DATA(data_room_entrance_is_skipped_by_a_key) {
    Game game(game_dir, Films::Shown);
    fl::Voyage& voyage = game.voyage;
    if (!game.enter()) return check(false, "nothing plays at the dealer");
    voyage.press(' ');
    check(voyage.film() != nullptr, "a key still held from before does not end it");
    voyage.advance(0.1);
    for (int i = 0; i < 60; ++i) voyage.advance(kStep);
    voyage.press(' ');
    check(!voyage.film(), "a key ends it");
    fl::Scene goods;
    voyage.visit()->entrance()->add(goods);
    check(goods.draws.size() > 10, "the goods stand there after skipping");
}

// Such a window stops the time of the mission: the scene behind it must not take the keys that close it.
RE_TEST_DATA(data_room_entrance_leaves_the_keys_to_a_window) {
    Game game(game_dir, Films::Shown);
    fl::Voyage& voyage = game.voyage;
    voyage.begin_mission("M01b", nullptr);
    voyage.land(kBase);
    for (int i = 0; i < 60 * 5; ++i) {  // what the mission has in store there
        voyage.advance(kStep);
        if (voyage.story()->paused() || voyage.film()) voyage.press(re::kVkReturn);
    }
    voyage.enter_room("Equipment");
    voyage.advance(kStep * 2);
    check(voyage.film() && !voyage.story()->film(), "nothing plays at the dealer");
    fl::MissionAct window;
    window.kind = fl::MissionActKind::Popup;
    fl::IniValue text;
    text.text = "21893";
    window.args = {text, text};
    voyage.story()->act(window);
    check(voyage.story()->paused(), "no window");
    voyage.press(re::kVkReturn);
    check(!voyage.story()->paused(), "the window does not close");
    check(voyage.film() != nullptr, "the key ended the scene too");
}

RE_TEST_DATA(data_room_entrance_is_passed_over_where_nobody_watches) {
    Game game(game_dir, Films::PassedOver);
    const fl::RoomEntrance* entrance = game.enter();
    check(entrance && !game.voyage.film(), "the goods stand there at once");
}

// All of them name a script that can be read, comes to its end and leaves goods.
RE_TEST_DATA(data_room_entrance_of_every_base) {
    const fl::Install install = fl::open_install(game_dir);
    const std::shared_ptr<const fl::OwnShip> ship =
        fl::own_ship(std::shared_ptr<const fl::Asset>(fl::load_ship_asset(fl::find_ship(install, "li_elite"))));
    size_t rooms = 0;
    std::string wrong;
    for (const auto& base : fl::load_bases(install)) {
        const fl::BaseRooms known = fl::load_base_rooms(install, base.first);
        for (const fl::Room& room : known.rooms) {
            if (room.entrance.empty()) continue;
            ++rooms;
            fl::RoomEntrance entrance(install, fl::load_stage(install, room), room.entrance, ship);
            const bool takes_ship = entrance.film()->has_ship();
            entrance.finish();
            fl::Scene goods;
            entrance.add(goods);
            if (!takes_ship || entrance.film() || goods.draws.size() < 10 || draws_of(goods, *ship->asset))
                wrong += " " + base.first + "/" + room.nickname;
        }
    }
    check(rooms == 19, "rooms with an entrance: " + std::to_string(rooms));
    check(wrong.empty(), "wrong in:" + wrong);
}
