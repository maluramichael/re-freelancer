// The ship the player flies in the rooms of the bases and in the films that name "PlayerShip".
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/room.h"
#include "data/ships.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/own_ship.h"
#include "game/room_view.h"
#include "game/scene_view.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr double kStep = 1.0 / 60;
constexpr const char* kKing = "missions\\m01a\\M001a_s006x_Li01_02_nrml.ini";

fl::Vec3 place_of(const fl::Mat4& at) {
    return {at.m[0][3], at.m[1][3], at.m[2][3]};
}

bool same_place(const fl::Mat4& a, const fl::Mat4& b) {
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
            if (std::fabs(a.m[row][column] - b.m[row][column]) > 0.01f) return false;
    return true;
}

fl::Mat4 mount_of(const fl::Asset& ship) {
    for (const fl::Hardpoint& point : ship.model.hardpoints)
        if (fl::same_name(point.name, "HpMount")) return point.transform;
    check(false, "a ship without HpMount");
    return {};
}

// How often the scene shows the ship with its HpMount on that place, every draw of it counted. The light makes vertices
// of its own, the indices stay those of the model.
size_t times_shown(const fl::Scene& scene, const fl::Asset& ship, const fl::Mat4& place) {
    fl::Scene alone;
    alone.view = scene.view;
    alone.projection = scene.projection;
    alone.culling = scene.culling;
    fl::add_model(alone, ship.model, ship.materials, place * fl::inverse_rigid(mount_of(ship)));
    size_t shown = 0;
    for (const fl::Draw& own : alone.draws)
        for (const fl::Draw& draw : scene.draws)
            shown += draw.indices == own.indices && same_place(draw.world, own.world);
    return alone.draws.empty() ? 0 : shown / alone.draws.size();
}

// Draws of that ship, wherever they are.
size_t draws_of(const fl::Scene& scene, const fl::Asset& ship) {
    size_t count = 0;
    for (const auto& mesh : ship.model.meshes)
        for (const fl::Draw& draw : scene.draws)
            count += !mesh.second.indices.empty() && draw.indices >= mesh.second.indices.data() &&
                     draw.indices < mesh.second.indices.data() + mesh.second.indices.size();
    return count;
}

void picture(const fl::Scene& scene, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/own-ship-" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// The room or film with the ship and, for the eye, without it.
void pictures(fl::Voyage& voyage, const std::string& name) {
    if (!std::getenv("FREELANCER_PICTURES")) return;
    picture(voyage.show(kWide), name);
    const std::shared_ptr<const fl::OwnShip> ship = voyage.visit()->ship();
    voyage.visit()->set_ship(nullptr);
    picture(voyage.show(kWide), name + "-without");
    voyage.visit()->set_ship(ship);
}

// The model is that of the ship the player has now.
void check_model(const fl::Install& install, fl::Voyage& voyage) {
    const std::shared_ptr<const fl::OwnShip> own = voyage.visit()->ship();
    check(own != nullptr, "the base knows no ship");
    const std::unique_ptr<fl::Asset> asked = fl::load_ship_asset(fl::find_ship(install, voyage.player().ship));
    check(same_place(mount_of(*own->asset), mount_of(*asked)) &&
              own->asset->model.parts.size() == asked->model.parts.size() &&
              own->asset->model.meshes.size() == asked->model.meshes.size(),
          "the base shows another ship than " + voyage.player().ship);
}

fl::Mat4 berth(fl::Voyage& voyage) {
    const fl::Stage& stage = voyage.visit()->stage();
    const auto found = stage.markers.find(voyage.visit()->room_data()->ship_place);
    check(found != stage.markers.end(), "no place for the ship in " + voyage.visit()->room());
    return found == stage.markers.end() ? fl::Mat4{} : found->second;
}

void check_room(const fl::Install& install, fl::Voyage& voyage, const std::string& name) {
    check_model(install, voyage);
    const fl::Asset& ship = *voyage.visit()->ship()->asset;
    const fl::Scene scene = voyage.show(kWide);
    check(times_shown(scene, ship, berth(voyage)) == 1, name + ": the ship does not stand on its place");
    pictures(voyage, name);
}

// Waits for the film with King on the landing pad, in which the ship comes down, and looks at the ship in it.
void check_king(const fl::Install& install, fl::Voyage& voyage, const std::string& name) {
    for (int i = 0; i < 60 * 10 && !voyage.story()->film(); ++i) voyage.advance(kStep);
    const fl::SceneView* film = voyage.story()->film();
    check(film && fl::lower(voyage.story()->film_file()).find("s006x") != std::string::npos, name + ": no film");
    if (!film) return;
    check(film->has_ship(), name + ": the film does not know the ship");
    check_model(install, voyage);
    const fl::Vec3 start = place_of(film->ship_place());
    float way = 0;
    for (int second = 1; second <= 26 && voyage.story()->film() == film; ++second) {
        for (int i = 0; i < 60; ++i) voyage.advance(kStep);
        if (voyage.story()->film() != film) break;
        const fl::Asset& ship = *voyage.visit()->ship()->asset;
        const fl::Scene scene = voyage.show(kWide, fl::Culling::None);
        const size_t shown = times_shown(scene, ship, film->ship_place());
        check(shown == 1, name + ": the ship is there " + std::to_string(shown) + " times");
        fl::Scene once;
        once.view = scene.view;
        once.projection = scene.projection;
        once.culling = scene.culling;
        fl::add_model(once, ship.model, ship.materials, film->ship_place() * voyage.visit()->ship()->seat);
        check(draws_of(scene, ship) == once.draws.size(), name + ": a second ship stands in the room");
        way = std::max(way, fl::length(place_of(film->ship_place()) - start));
        pictures(voyage, name + "-" + std::to_string(second));
    }
    check(way > 1, name + ": the film does not move the ship");
    voyage.press(' ');
    for (int i = 0; i < 60; ++i) voyage.advance(kStep);
    check(!voyage.story()->film(), name + ": not skipped");
}

// At the counter of the ship dealer: buys the ship of that name with the keys.
void buy(fl::Voyage& voyage, const std::string& package) {
    voyage.enter_room("ShipDealer");
    check(voyage.dealer() != nullptr, "nobody sells ships here");
    if (!voyage.dealer()) return;
    for (int i = 0; i < 100 && !fl::same_name(voyage.dealer()->item(voyage.player()), package); ++i)
        voyage.press(re::kVkDown);
    const std::string bought = voyage.dealer()->item(voyage.player());
    voyage.press(re::kVkAdd);
    check(fl::same_name(bought, package) && voyage.dealer()->message().empty(),
          package + ": " + voyage.dealer()->message());
}

}  // namespace

RE_TEST(own_ship_stands_on_its_mount) {
    auto asset = std::make_shared<fl::Asset>();
    check(place_of(fl::own_ship(asset)->seat).y == 0, "without HpMount the middle of the ship is on the place");
    fl::Hardpoint mount;
    mount.name = "hpmount";
    mount.transform = fl::translation({0, -4, 1});
    asset->model.hardpoints.push_back(mount);
    const fl::Vec3 seat = place_of(fl::own_ship(asset)->seat);
    check(seat.y == 4 && seat.z == -1, "the ship is not lifted onto its feet");
}

// The film s006x marks the ship as hidden; the original does not read that for the ship of the player.
RE_TEST_DATA(data_own_ship_in_a_film_and_after_buying_another) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    voyage.begin_mission("M01b", nullptr);
    fl::PlayerState player = voyage.player();
    player.money = 1000000;
    voyage.set_player(player);
    const std::string first = voyage.player().ship;
    voyage.land("Li01_02_base");
    check_king(install, voyage, "film-" + first);
    check_room(install, voyage, "room-" + first);

    const std::string room = voyage.visit()->room();
    buy(voyage, "lfr_package");
    const std::string second = voyage.player().ship;
    check(!fl::same_name(first, second), "still the ship " + first);
    check(voyage.visit()->room() == room, "the counter is in another room");
    check_room(install, voyage, "room-" + second);

    fl::MissionAct again;
    again.kind = fl::MissionActKind::AddScene;
    fl::IniValue file;
    file.text = kKing;
    again.args = {file};
    voyage.land("Li01_02_base");
    voyage.story()->act(again);
    check_king(install, voyage, "film-" + second);
}

// Every room with a [PlayerShipPlacement] has the marker it names, and draws the ship there.
RE_TEST_DATA(data_own_ship_stands_in_every_room_that_has_a_place_for_it) {
    const fl::Install install = fl::open_install(game_dir);
    const std::shared_ptr<const fl::OwnShip> ship =
        fl::own_ship(std::shared_ptr<const fl::Asset>(fl::load_ship_asset(fl::find_ship(install, "li_elite"))));
    size_t rooms = 0;
    std::string wrong;
    for (const auto& base : fl::load_bases(install)) {
        const fl::BaseRooms known = fl::load_base_rooms(install, base.first);
        for (const fl::Room& room : known.rooms) {
            if (room.ship_place.empty()) continue;
            ++rooms;
            fl::RoomView view(install, room, {});
            view.set_ship(ship);
            const auto place = view.stage().markers.find(room.ship_place);
            const fl::Scene scene = view.scene(kWide, 0, nullptr, fl::Culling::None);
            if (place == view.stage().markers.end() || times_shown(scene, *ship->asset, place->second) != 1)
                wrong += " " + base.first + "/" + room.nickname;
        }
    }
    check(rooms > 200, "rooms with a place for the ship: " + std::to_string(rooms));
    check(wrong.empty(), "no ship in:" + wrong);
}

// Scenes name the effect "PlayerShipEngines" for the engines of the ship. What plays is the flame of the engine it has
// mounted, at each nozzle: the particles of that name are a flare many times as large.
RE_TEST_DATA(data_own_ship_burns_its_own_engine_in_a_scene) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.land("Li01_01_Base");
    const fl::OwnShip& own = *voyage.visit()->ship();
    check(own.flames.size() == 1 && own.flames[0].drive == fl::EffectDrive::Flame, "one nozzle, one flame");
    if (own.flames.empty()) return;

    const std::string script = fl::resolve(install.data_dir, "scripts/bases/li_01_equipment_carts_01.thn");
    const auto play = [&](std::vector<fl::EffectMount> flames) {
        fl::SceneRole role;
        role.ship = fl::own_ship(own.asset, std::move(flames));
        auto view = std::make_unique<fl::SceneView>(install, voyage.visit()->stage(), script, role);
        for (int tick = 0; tick < 60 * 3; ++tick) view->step();
        return view;
    };
    const auto bare = play({}), burning = play(own.flames);
    check(burning->particles() > bare->particles(), "the engine does not burn");

    // The effects are drawn last, so what the flame adds is at the end of one scene and missing in the other.
    fl::Scene without, with;
    bare->add(without);
    burning->add(with);
    const fl::Vec3 nozzle = place_of(burning->ship_place() * own.seat * own.flames[0].place);
    float reach = 0;
    size_t near_nozzle = 0;
    for (const fl::Draw& draw : with.draws) {
        if (!draw.backdrop) continue;
        for (size_t i = 0; i + 3 < draw.vertex_count; i += 4) {
            const fl::Vec3 middle = (draw.vertices[i].position + draw.vertices[i + 3].position) * 0.5f;
            if (fl::length(middle - nozzle) > 3) continue;
            ++near_nozzle;
            reach = std::max(reach, fl::length(draw.vertices[i].position - nozzle));
        }
    }
    std::printf("     particles %zu and %zu, %zu at the nozzle, reach %.2f m\n", bare->particles(),
                burning->particles(), near_nozzle, reach);
    check(with.draws.size() > without.draws.size() && near_nozzle > 0, "no flame at the nozzle");
    check(reach < 1.5f, "the flame of an idling engine reaches " + std::to_string(reach) + " m");
}
