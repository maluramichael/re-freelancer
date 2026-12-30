// The equipment on the outside of the player's ship: on the pad, in films, in flight and in the jump tunnel.
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/flight_stats.h"
#include "data/install.h"
#include "data/moving.h"
#include "data/ships.h"
#include "data/texts.h"
#include "game/attachment.h"
#include "game/flight_view.h"
#include "game/own_ship.h"
#include "game/scene_view.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr const char* kBase = "Li01_01_Base";
constexpr const char* kGun = "li_gun01_mark01";

fl::Vec3 middle(const fl::Mat4& at) {
    return fl::transform_point(at, {});
}

// Whether the scene has every draw of the piece where it belongs. A gun in flight turns, so only its place counts.
bool shows(const fl::Scene& scene, const fl::Attachment& piece, const fl::Mat4& hull) {
    fl::Scene alone;
    alone.view = scene.view;
    alone.projection = scene.projection;
    fl::add_attachment(alone, piece, hull);
    return !alone.draws.empty() && std::all_of(alone.draws.begin(), alone.draws.end(), [&](const fl::Draw& own) {
        return std::any_of(scene.draws.begin(), scene.draws.end(), [&](const fl::Draw& draw) {
            return draw.index_count == own.index_count && draw.vertex_count == own.vertex_count &&
                   std::equal(own.indices, own.indices + own.index_count, draw.indices) &&
                   fl::length(middle(draw.world) - middle(own.world)) < 0.5f;
        });
    });
}

void picture(const fl::Scene& scene, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/attachment-" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// In a hangar with the ship close to the camera, with its equipment and, for the eye, without.
void hangar_pictures(fl::Voyage& voyage) {
    if (!std::getenv("FREELANCER_PICTURES")) return;
    voyage.land("Li01_05_Base");
    picture(voyage.show(kWide), "hangar-with");
    voyage.visit()->set_ship(fl::own_ship(voyage.visit()->ship()->asset));
    picture(voyage.show(kWide), "hangar-without");
}

// The gun that hangs, or would hang, on that hardpoint.
fl::Attachment gun_on(const fl::Install& install, const fl::Asset& ship, const std::string& hardpoint,
                      fl::LevelsBy levels) {
    const std::vector<fl::Attachment> found =
        fl::AttachmentLibrary(install).of(ship.model, {{kGun, hardpoint}}, levels);
    check(found.size() == 1, "no gun for " + hardpoint);
    return found.empty() ? fl::Attachment{} : found.front();
}

bool on_the_pad(const fl::Install& install, fl::Voyage& voyage, const std::string& hardpoint) {
    const fl::OwnShip& own = *voyage.visit()->ship();
    const fl::Stage& stage = voyage.visit()->stage();
    const auto berth = stage.markers.find(voyage.visit()->room_data()->ship_place);
    check(berth != stage.markers.end(), "no place for the ship in " + voyage.visit()->room());
    if (berth == stage.markers.end()) return false;
    return shows(voyage.show(kWide), gun_on(install, *own.asset, hardpoint, fl::LevelsBy::Model),
                 berth->second * own.seat);
}

// Takes off, looks and lands again.
bool in_flight(const fl::Install& install, fl::Voyage& voyage, const std::string& hardpoint, const std::string& name) {
    const std::unique_ptr<fl::Asset> ship = fl::load_ship_asset(fl::find_ship(install, voyage.player().ship));
    voyage.launch(kBase);
    for (int i = 0; i < 50; ++i) voyage.advance(0.1);
    const fl::Scene scene = voyage.show(kWide);
    picture(scene, "flight-" + name);
    const fl::ShipState& state = voyage.space().ship();
    const bool seen = shows(scene, gun_on(install, *ship, hardpoint, fl::LevelsBy::Ini),
                            fl::translation(state.position) * state.rotation);
    voyage.land(kBase);
    return seen;
}

// At the counter: the line of the ship's list with the gun, and that key on it.
void at_the_counter(fl::Voyage& voyage, int key) {
    voyage.enter_room("Equipment");
    check(voyage.dealer() != nullptr, "nobody sells equipment here");
    if (!voyage.dealer()) return;
    voyage.press(re::kVkTab);
    for (int i = 0; i < 100 && !fl::same_name(voyage.dealer()->item(voyage.player()), kGun); ++i)
        voyage.press(re::kVkDown);
    check(fl::same_name(voyage.dealer()->item(voyage.player()), kGun), "the ship has no such gun");
    voyage.press(key);
    check(voyage.dealer()->message().empty(), voyage.dealer()->message());
}

std::vector<std::string> gun_places(const fl::Voyage& voyage) {
    std::vector<std::string> places;
    for (const fl::Mounted& piece : voyage.player().equipment)
        if (fl::same_name(piece.item, kGun)) places.push_back(piece.hardpoint);
    return places;
}

}  // namespace

RE_TEST_DATA(data_a_gun_of_the_dealer_hangs_on_the_ship) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    hangar_pictures(voyage);
    voyage.land(kBase);
    const std::vector<std::string> before = gun_places(voyage);
    check(before.size() == 2, "the first ship has two guns");
    for (const std::string& place : before) check(on_the_pad(install, voyage, place), "not on the pad: " + place);

    at_the_counter(voyage, re::kVkSubtract);
    const std::vector<std::string> left = gun_places(voyage);
    check(left.size() == 1, "one gun is taken off");
    if (left.size() != 1) return;
    const std::string bare = before[0] == left[0] ? before[1] : before[0];
    voyage.land(kBase);
    check(!on_the_pad(install, voyage, bare), "still on the pad: " + bare);
    check(on_the_pad(install, voyage, left[0]), "the other gun is gone too");
    check(!in_flight(install, voyage, bare, "one-gun"), "still there in flight: " + bare);

    // Only the piece in the hold can be mounted: the first line with the gun is the one still on the ship.
    fl::PlayerState player = voyage.player();
    player.equipment.erase(std::remove_if(player.equipment.begin(), player.equipment.end(),
                                          [](const fl::Mounted& piece) { return fl::same_name(piece.item, kGun); }),
                           player.equipment.end());
    voyage.set_player(player);
    check(!on_the_pad(install, voyage, left[0]), "a gun without being mounted");
    at_the_counter(voyage, re::kVkAdd);
    const std::vector<std::string> mounted = gun_places(voyage);
    check(mounted.size() == 1, "the gun of the hold is mounted");
    if (mounted.size() != 1) return;
    voyage.land(kBase);
    check(on_the_pad(install, voyage, mounted[0]), "mounted, but not on the pad: " + mounted[0]);
    check(in_flight(install, voyage, mounted[0], "mounted"), "mounted, but not in flight: " + mounted[0]);
}

RE_TEST_DATA(data_thruster_and_shield_hang_on_the_ship_everywhere) {
    const fl::Install install = fl::open_install(game_dir);
    const auto ship = std::shared_ptr<const fl::Asset>(fl::load_ship_asset(fl::find_ship(install, "li_elite")));
    const std::vector<fl::Mounted> equipment = {{kGun, "HpWeapon01"},
                                                {"ge_s_thruster_01", "HpThruster01"},
                                                {"shield01_mark01_lf", "HpShield01"},
                                                {"li_elite_power01", "HpWeapon02"},
                                                {kGun, "HpNothing"}};
    fl::AttachmentLibrary library(install);
    const std::vector<fl::Attachment> flown = library.of(ship->model, equipment, fl::LevelsBy::Ini);
    const std::vector<fl::Attachment> parked = library.of(ship->model, equipment, fl::LevelsBy::Model);
    check(flown.size() == 3 && parked.size() == 3, "gun, thruster and shield generator, nothing else");
    if (flown.size() != 3 || parked.size() != 3) return;
    check(flown[0].aims && !flown[1].aims && !flown[2].aims, "only the gun aims");

    fl::FlightView view(install, "li_elite");
    view.set_attached(flown);
    fl::Space space(install, fl::load_flight_stats(install, "li_elite", std::set<std::string>{}));
    space.enter("Li01");
    fl::ShipState aside = space.ship();
    aside.position = {-30000, 500, -20000};  // away from the sun in the middle
    space.put(aside);
    const fl::Mat4 hull = fl::translation(space.ship().position) * space.ship().rotation;
    // Thruster and shield generator are drawn up to 20 m away (LODranges), nearer than any chase camera stands.
    const fl::StageCamera near_ship = fl::watching(middle(hull) + fl::Vec3{9, 6, 9}, middle(hull));
    const fl::Scene flight = view.show(space, kWide, 0, &near_ship);
    picture(flight, "flight-near");
    view.set_attached(parked);  // the tunnel has only the chase camera
    const fl::Scene tunnel = view.ship_alone(space, kWide);
    picture(tunnel, "tunnel");
    for (size_t i = 0; i < flown.size(); ++i) {
        check(shows(flight, flown[i], hull) != flown[i].aims, "in flight all but the gun, that is for GunView");
        check(shows(tunnel, parked[i], hull), "in the tunnel all of it");
    }

    fl::SceneRole role;
    role.ship = fl::own_ship(ship, {}, parked);
    const std::string script = fl::resolve(install.data_dir, "scripts/bases/li_01_equipment_carts_01.thn");
    fl::SceneView film(install, {}, script, role);
    film.step();
    fl::Scene scene;
    film.add(scene);
    check(film.has_ship(), "the film has no ship");
    for (const fl::Attachment& piece : parked)
        check(shows(scene, piece, film.ship_place() * role.ship->seat), "not in the film");
}
