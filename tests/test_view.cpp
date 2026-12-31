// The cockpit view and the map of a system.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "assets/ini.h"
#include "assets/model.h"
#include "audio/mixer.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/ships.h"
#include "game/cockpit.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

using re::test::check;

// The translations of view and world cancel. Summed in float, 4097 * (1 + 1/4096) rounds to 4098 and nothing is left.
RE_TEST(render_the_clip_matrix_keeps_what_the_distances_cancel) {
    fl::Mat4 view, world;
    view.m[0][0] = 1.0f + 1.0f / 4096;
    view.m[0][3] = -4098;
    world.m[0][3] = 4097;
    check(fl::clip_matrix({}, view, world).m[0][3] == 1.0f / 4096, "the small rest of two large translations");
}

// A draw of the front layer lies over what is nearer, and the fog leaves it alone.
RE_TEST(render_the_front_layer) {
    fl::Vertex corners[2][3];
    const std::uint16_t indices[3] = {0, 1, 2};
    fl::Scene scene;
    scene.projection = fl::perspective(1.0f, 1.0f, 0.1f, 100.0f);
    scene.lightings = {fl::grey_lighting({0, 0, 1})};
    for (int i = 0; i < 2; ++i) {
        const float z = i == 0 ? -3.0f : -6.0f;
        const fl::Vec3 at[3] = {{-1, -1, z}, {1, -1, z}, {0, 1, z}};
        for (int c = 0; c < 3; ++c) corners[i][c] = {at[c], {0, 0, 1}, 0xFFFFFFFFu, 0, 0};
        fl::Draw draw;
        draw.vertices = corners[i];
        draw.vertex_count = 3;
        draw.indices = indices;
        draw.index_count = 3;
        draw.color = i == 0 ? 0xFF00FF00u : 0xFFFF0000u;
        scene.draws.push_back(draw);
    }
    scene.draws[1].front = true;
    scene.fog = {0xFF0000FFu, 0.5f, 1.0f, 0};
    const fl::Image image = fl::render_software(scene, 64, 64);
    check(image.pixels[32 * 64 + 32] == 0xFFFF0000u, "the farther triangle of the front layer, without fog");
}

// Every ship that names a cockpit has one that loads, with a camera to look from.
RE_TEST_DATA(data_cockpits_of_all_ships) {
    const fl::Install install = fl::open_install(game_dir);
    int ships = 0, loaded = 0;
    for (const fl::DataFile& file : install.data_files) {
        if (file.key != "ships" || file.path.empty()) continue;
        for (const fl::IniSection& section : fl::parse_ini(fl::read_file(file.path))) {
            if (!fl::same_name(section.name, "Ship") || fl::text_value(section, "cockpit").empty()) continue;
            ++ships;
            const fl::ShipArch arch = fl::find_ship(install, fl::text_value(section, "nickname"));
            const fl::Model hull = fl::load_model(fl::Utf::parse(fl::read_file(arch.model)));
            if (fl::Cockpit::load(install, arch, hull))
                ++loaded;
            else
                std::printf("     no cockpit for %s\n", arch.nickname.c_str());
        }
    }
    std::printf("     %d of %d cockpits\n", loaded, ships);
    check(ships >= 30 && loaded == ships, "all cockpits");
}

namespace {

constexpr int kWidth = 1280, kHeight = 720;

struct Flying {
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    fl::FrontEnd front;

    Flying(const std::string& game, const std::string& place)
        : front(fl::open_install(game), ini, mixer,
                [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); }) {
        front.frame(0.0, kWidth, kHeight);
        front.fly({place, "", 1});
    }

    fl::Image picture(const char* name) {
        const fl::Image image = fl::render_software(front.frame(0.0, kWidth, kHeight), kWidth, kHeight);
        // With FREELANCER_PICTURES=<folder> the pictures are written there, to look at them.
        const char* folder = std::getenv("FREELANCER_PICTURES");
        if (folder) fl::write_bmp(std::string(folder) + "/" + name + ".bmp", image);
        return image;
    }

    void pass(double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 10); ++i) front.voyage()->advance(0.1);
    }

    // Clicks where the thing is on the map of the last picture.
    bool click_on(const std::string& nickname) {
        const int thing = front.voyage()->space().sector().find(nickname);
        fl::Point share{0, 0};
        if (thing < 0 || !front.voyage()->map().spot(thing, share)) return false;
        front.click(static_cast<int>(share.x * kWidth), static_cast<int>(share.y * kHeight));
        front.button_up();
        return true;
    }

    std::string target() {
        const fl::Space& space = front.voyage()->space();
        return space.target() < 0 ? "" : space.sector().things[static_cast<size_t>(space.target())].object.nickname;
    }
};

double changed(const fl::Image& a, const fl::Image& b) {
    size_t different = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) different += a.pixels[i] != b.pixels[i];
    return static_cast<double>(different) / static_cast<double>(a.pixels.size());
}

}  // namespace

// Ctrl+V puts the eye into the ship: the cockpit is drawn around it, and the same keys lead out again.
RE_TEST_DATA(data_cockpit_view_and_back) {
    Flying flight(game_dir, "Li01_01_Base");
    flight.pass(4);  // the camera of the dock looks for the first 3 s
    const fl::Image chase = flight.picture("chase");
    check(!flight.front.voyage()->cockpit(), "a flight starts behind the ship");
    flight.front.key('V');
    flight.front.release('V');
    check(!flight.front.voyage()->cockpit(), "V alone does nothing");

    flight.front.key(re::kVkControl);
    flight.front.key('V');
    flight.front.release('V');
    check(flight.front.voyage()->cockpit(), "Ctrl+V: in the seat");
    const fl::Scene scene = flight.front.frame(0.0, kWidth, kHeight);
    size_t interior = 0;
    for (const fl::Draw& draw : scene.draws) interior += draw.front ? 1 : 0;
    check(interior >= 3, "the cockpit model is drawn: " + std::to_string(interior) + " draws");
    const fl::Image inside = flight.picture("cockpit");
    check(changed(chase, inside) > 0.03, "another picture");
    fl::Scene bare = scene;
    bare.draws.resize(bare.draws.size() - interior);
    const double covered = changed(fl::render_software(bare, kWidth, kHeight), inside);
    std::printf("     the cockpit covers %.0f %% of the picture\n", covered * 100);
    // The open canopy of the starting ship is a rim at the bottom at the 70 degrees of Cameras.ini.
    check(covered > 0.02 && covered < 0.5, "around the view, not in place of it");

    flight.front.key('V');
    flight.front.release(re::kVkControl);
    check(!flight.front.voyage()->cockpit(), "and out again");
    check(changed(chase, flight.picture("chase-again")) == 0, "the same picture as before");
}

// F6 opens the map: a click or the arrows set the target, goto and dock work from there.
RE_TEST_DATA(data_nav_map_sets_the_target) {
    Flying flight(game_dir, "Li01_01_Base");
    fl::Voyage& voyage = *flight.front.voyage();
    fl::Space& space = voyage.space();
    flight.pass(2);
    flight.front.key(re::kVkF6);
    check(voyage.map().open(), "F6 opens the map");
    flight.picture("map");

    std::map<fl::PlaceKind, int> kinds;
    for (const fl::Thing& thing : space.sector().things) ++kinds[fl::place_kind(thing)];
    using fl::PlaceKind;
    std::printf("     %d planets, %d stations, %d docking rings, %d gates, %d holes, %d lane rings\n",
                kinds[PlaceKind::Planet], kinds[PlaceKind::Station], kinds[PlaceKind::Ring], kinds[PlaceKind::Gate],
                kinds[PlaceKind::Hole], kinds[PlaceKind::Lane]);
    check(kinds[PlaceKind::Planet] >= 2 && kinds[PlaceKind::Station] >= 3 && kinds[PlaceKind::Ring] >= 1 &&
              kinds[PlaceKind::Gate] >= 2 && kinds[PlaceKind::Lane] >= 20,
          "the places of New York");

    check(flight.click_on("Li01_to_Li02"), "the gate is on the map");
    check(flight.target() == "Li01_to_Li02", "a click sets the target: " + flight.target());
    flight.picture("map-target");
    flight.front.key(re::kVkF2);
    check(space.current_order() == fl::Order::Goto, "goto from the map");
    flight.pass(1);
    check(space.current_order() == fl::Order::Goto, "the open map does not take the order back");

    const int before = space.target();
    flight.front.key(re::kVkDown);
    check(space.target() != before && space.target() >= 0, "down chooses the next place");
    flight.front.key(re::kVkUp);
    check(space.target() == before, "up the one before");
    check(space.ship().throttle >= 0, "the arrows do not touch the throttle");

    flight.front.key(re::kVkEscape);
    check(!voyage.map().open() && flight.front.screen() == fl::Screen::Space, "Escape closes the map first");
    flight.front.key(re::kVkF6);
    flight.front.key(re::kVkF6);
    check(!voyage.map().open(), "and F6 closes it too");
}

// From the map back to the dock one came from.
RE_TEST_DATA(data_nav_map_docks) {
    Flying flight(game_dir, "Li01_01_Base");
    fl::Voyage& voyage = *flight.front.voyage();
    flight.pass(5);
    const int dock = voyage.space().sector().find_base("Li01_01_Base");
    check(dock >= 0, "the dock of Manhattan");
    const std::string ring = voyage.space().sector().things[static_cast<size_t>(dock)].object.nickname;
    flight.front.key(re::kVkF6);
    flight.picture("map-manhattan");
    check(flight.click_on(ring) && flight.target() == ring, "the docking ring can be clicked: " + flight.target());
    flight.front.key(re::kVkF3);
    for (int i = 0; i < 600 && voyage.docked().empty(); ++i) flight.pass(0.5);
    check(fl::same_name(voyage.docked(), "Li01_01_Base"), "docked from the map");
    check(!voyage.map().open(), "the map closes on landing");
}
