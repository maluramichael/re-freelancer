// A launch and a landing as the original shows them: from the camera of the dock, with the controls taken away.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/space.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"
#include "ui/painter.h"

namespace {
using re::test::check;

constexpr float kWide = 16.0f / 9;
constexpr bool kGerman = false;
constexpr int kRightButton = 2;

// With FREELANCER_PICTURES=<folder> the pictures can be looked at.
void picture(fl::Voyage& voyage, const std::string& name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    const std::string number = std::to_string(100 + std::lround(voyage.space().time() * 2));
    fl::Scene scene = voyage.show(kWide);
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0u}}; });
    fl::Painter painter(scene, texts, 640, 360);
    voyage.draw_hud(painter);
    fl::write_bmp(std::string(folder) + "/" + name + "-" + number + ".bmp", fl::render_software(scene, 640, 360));
}

fl::Vec3 eye_of(fl::Voyage& voyage) {
    return fl::transform_point(fl::inverse_rigid(voyage.show(kWide).view), {});
}

// Everything a hand could do to the ship and its guns at once.
void hold_everything(fl::Voyage& voyage) {
    voyage.press(re::kVkSpace);
    voyage.point(1, 1);
    for (const int code : {static_cast<int>('W'), static_cast<int>('A'), static_cast<int>('Z'),
                           static_cast<int>(re::kVkTab), kRightButton})
        voyage.press(code);
}

void meddle(fl::Voyage& voyage) {
    for (const int code :
         {static_cast<int>('Q'), static_cast<int>('E'), static_cast<int>('T'), static_cast<int>(re::kVkF2)}) {
        voyage.press(code);
        voyage.release(code);
    }
}

enum class Hands { Off, On };

struct Flight {
    std::vector<fl::Vec3> places;  // while the bars stand, one per tenth of a second
    bool fired = false;
};

// The launch from a base and the next three seconds under the player's hands, or without them.
Flight launch(const fl::Install& install, const fl::Texts& texts, Hands hands) {
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    if (hands == Hands::On) hold_everything(voyage);
    Flight flight;
    while (voyage.space().launching_or_docking()) {
        if (hands == Hands::On) check(!voyage.thrusting(), "no thruster to be heard");
        voyage.advance(0.1);
        if (!voyage.space().launching_or_docking()) break;  // the lock ended within this tenth
        flight.places.push_back(voyage.space().ship().position);
        flight.fired |= voyage.skirmish().player() != 0 && !voyage.skirmish().battle().shots().empty();
    }
    if (hands == Hands::On) {
        const fl::Vec3 nose = fl::forward_of(voyage.space().ship());
        for (int i = 0; i < 10; ++i) voyage.advance(0.1);
        check(fl::dot(nose, fl::forward_of(voyage.space().ship())) < 0.95f, "afterwards the ship obeys");
        check(!voyage.skirmish().battle().shots().empty(), "and its guns fire");
    }
    return flight;
}

Flight dock(const fl::Install& install, const fl::Texts& texts, Hands hands) {
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    fl::Space& space = voyage.space();
    const int base = space.sector().find_base("Li01_01_Base");
    space.select(base);
    space.order(fl::Order::Dock);
    for (int i = 0; i < 3000 && !space.docking(); ++i) voyage.advance(0.1);
    if (hands == Hands::On) hold_everything(voyage);
    Flight flight;
    for (int i = 0; i < 300 && voyage.docked().empty(); ++i) {
        if (hands == Hands::On) {
            meddle(voyage);
            check(!voyage.cancel(), "nothing to stop");
            check(space.target() == base && space.current_order() == fl::Order::Dock, "target and order stay");
        }
        voyage.advance(0.1);
        flight.places.push_back(space.ship().position);
        flight.fired |= voyage.skirmish().player() != 0 && !voyage.skirmish().battle().shots().empty();
    }
    check(!voyage.docked().empty(), "docked");
    return flight;
}

void check_same(const Flight& free, const Flight& held, const std::string& what) {
    check(free.places.size() == held.places.size() && free.places.size() > 20, what + " takes as long");
    float off = 0;
    for (size_t i = 0; i < std::min(free.places.size(), held.places.size()); ++i)
        off = std::max(off, fl::length(free.places[i] - held.places[i]));
    check(off == 0, what + " goes the same way: " + std::to_string(off));
    check(!held.fired, what + " without a shot");
}

}  // namespace

RE_TEST_DATA(data_controls_are_locked_at_a_launch_and_into_a_base) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    check_same(launch(install, texts, Hands::Off), launch(install, texts, Hands::On), "the launch");
    check_same(dock(install, texts, Hands::Off), dock(install, texts, Hands::On), "the landing");
}

RE_TEST_DATA(data_cameras_of_a_dock_watch_the_ship) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    for (const char* base : {"Li01_02_Base", "Li01_03_Base"}) {  // a ring and a battleship
        fl::Voyage voyage(install, texts, kGerman);
        voyage.launch(base);
        const std::string name = base;
        fl::Space& space = voyage.space();
        const int thing = space.sector().find_base(base);
        const fl::Thing& port = space.sector().things[static_cast<size_t>(thing)];
        check(port.dock_camera && port.launch_camera, name + " has both cameras");
        const auto seen = [&](fl::Vec3 camera, const std::string& when) {
            const fl::Scene scene = voyage.show(kWide);
            const fl::Vec3 ship = fl::transform_point(scene.view, space.ship().position);
            check(fl::length(eye_of(voyage) - camera) < 0.1f, name + ": the camera stands at its place " + when);
            check(ship.z < 0 && std::hypot(ship.x, ship.y) < 0.1f, name + ": and looks at the ship " + when);
        };
        for (int i = 0; i < 29; ++i) {
            if (i % 5 == 0) seen(port.launch_camera.value_or(fl::Vec3{}), "at the launch");
            if (i % 5 == 0) picture(voyage, name + "-launch");
            voyage.advance(0.1);
        }
        for (int i = 0; i < 60; ++i) voyage.advance(0.1);
        const float behind = fl::length(eye_of(voyage) - space.ship().position);
        check(behind < 100, name + ": the chase camera is back: " + std::to_string(behind));
        space.select(thing);
        space.order(fl::Order::Dock);
        bool watched = false;
        for (int i = 0; i < 3000 && voyage.docked().empty(); ++i) {
            if (space.docking()) {
                seen(port.dock_camera.value_or(fl::Vec3{}), "at the landing");
                if (i % 5 == 0) picture(voyage, name + "-dock");
                watched = true;
            }
            voyage.advance(0.1);
        }
        check(watched && !voyage.docked().empty(), name + ": docked under the eyes of the camera");
    }
}

// common.dll 0x062b0560: 390 m in 3 s, let go at 80 m/s 150 m before the mount, and nowhere against anything.
RE_TEST_DATA(data_launch_flies_out_on_rails) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FlightStats stats = fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout");
    int bases = 0;
    std::string stuck;
    for (const fl::StarSystem& system : fl::list_systems(install)) {
        fl::Space space(install, stats);
        space.enter(system.nickname);
        const size_t count = space.sector().things.size();
        for (size_t i = 0; i < count; ++i) {
            const fl::Thing& from = space.sector().things[i];
            if (!from.dockable || from.object.dock_with.empty()) continue;
            space.launch(static_cast<int>(i));
            const fl::Vec3 start = space.ship().position;
            while (space.launching_or_docking()) space.step({});
            const fl::Vec3 end = space.ship().position;
            const float way = fl::length(end - start);
            const float off = fl::length(end - from.launch_mount);
            const float speed = fl::length(space.ship().velocity);
            if (std::fabs(way - 390) > 1 || std::fabs(off - 150) > 1 || std::fabs(speed - 80) > 1)
                stuck += " way:" + from.object.nickname;
            for (int k = 0; k < 120; ++k) space.step({});
            if (fl::length(space.ship().position - end) < 100) stuck += " " + from.object.nickname;
            ++bases;
        }
    }
    check(bases > 150, std::to_string(bases) + " docks launch ships");
    check(stuck.empty(), "every ship gets away:" + stuck);
}

// A ship of a mission with a dock but no model, as the Osiris, launches too, and a mission may put the player elsewhere
// meanwhile.
RE_TEST_DATA(data_launch_from_a_dock_of_a_mission) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Space space(install, fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout"));
    space.enter("St01");
    const fl::Vec3 place{20000, 0, 20000};
    space.add_dock("osiris", "St01_02_Base", place);
    space.launch(space.sector().find("osiris"));
    while (space.launching_or_docking()) space.step({});
    check(std::fabs(fl::length(space.ship().position - place) - 150) < 1, "let go 150 m from its dock");
    space.launch(space.sector().find("osiris"));
    fl::ShipState elsewhere;
    elsewhere.position = {500, 0, 0};
    space.put(elsewhere);
    space.step({});
    check(!space.launching_or_docking() && fl::length(space.ship().position - elsewhere.position) < 1, "put elsewhere");
}

namespace {

// Orders the dock of that base and flies until its last seconds begin.
void approach(fl::Voyage& voyage, const std::string& base) {
    voyage.launch(base);
    for (int i = 0; i < 90; ++i) voyage.advance(0.1);  // far enough away to come back the usual way
    fl::Space& space = voyage.space();
    space.select(space.sector().find_base(base));
    space.order(fl::Order::Dock);
    for (int i = 0; i < 3000 && !space.docking(); ++i) voyage.advance(0.1);
    check(space.docking(), base + ": on the last leg");
}

}  // namespace

// freelancer.exe 0x00542da0, 0x00542e10, 0x0051eae0: through a ring for 3 s, faster and faster, black at the end.
RE_TEST_DATA(data_ring_is_flown_through_into_the_black) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    approach(voyage, "Li01_02_Base");
    const fl::Space& space = voyage.space();
    const fl::Thing& ring = space.sector().things[static_cast<size_t>(space.target())];
    const float gate = ring.mount_radius + fl::kShipRadius;
    const auto off = [&] { return fl::length(space.ship().position - ring.mount); };
    while (off() > gate && voyage.docked().empty()) voyage.advance(fl::kTick);
    double flown = 0, dark_at = -1;
    float darkest = 0, beyond = 0;
    while (voyage.docked().empty() && flown < 10) {
        check(space.launching_or_docking(), "the controls stay locked until the base is there");
        beyond = -fl::dot(space.ship().position - ring.mount, ring.outward);
        if (dark_at < 0 && space.darkness() > 0) dark_at = flown;
        darkest = std::max(darkest, space.darkness());
        voyage.advance(fl::kTick);
        flown += fl::kTick;
    }
    check(std::fabs(flown - 3) < 0.1, "3 s through the ring: " + std::to_string(flown));
    check(beyond > 100, "it is behind the ring then: " + std::to_string(beyond));
    check(std::fabs(dark_at - 1.9) < 0.1 && darkest == 1, "black within the last second: " + std::to_string(dark_at));
    check(space.darkness() == 0, "the base is not dark");
}

RE_TEST_DATA(data_ship_rises_level_into_a_battleship) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    approach(voyage, "Li01_03_Base");
    const fl::ShipState& ship = voyage.space().ship();
    const float below = ship.position.y;
    float tilt = 0;
    for (int i = 0; i < 300 && voyage.docked().empty(); ++i) {
        tilt = std::max(
            {tilt, std::fabs(fl::forward_of(ship).y), std::fabs(fl::transform_direction(ship.rotation, {1, 0, 0}).y)});
        check(voyage.space().darkness() == 0, "no fade at a battleship");
        voyage.advance(0.1);
    }
    check(!voyage.docked().empty(), "docked");
    check(ship.position.y - below > 80, "it came from below: " + std::to_string(ship.position.y - below));
    check(tilt < 0.1f, "level all the way up: " + std::to_string(tilt));
}
