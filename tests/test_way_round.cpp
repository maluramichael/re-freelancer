// The order to dock where the straight way ends at a wall, and the way out of berths behind parts of their station.
#include <string>

#include "data/flight_stats.h"
#include "data/install.h"
#include "game/flight.h"
#include "game/space.h"
#include "game/way_round.h"
#include "re/test.h"

using re::test::check;

namespace {

// A ship on its own in a system, 3000 m from the mount of a dock on one side, or anywhere.
struct Approach {
    fl::Space space;
    int dock;

    Approach(const std::string& game_dir, const std::string& system, const std::string& name)
        : space(fl::open_install(game_dir),
                fl::load_flight_stats(fl::open_install(game_dir), "ge_fighter", "msn_playerloadout")),
          dock(enter(system, name)) {
        check(dock >= 0, name + " is there");
    }

    int enter(const std::string& system, const std::string& name) {
        space.enter(system);
        return space.sector().find(name);
    }

    void come_from(fl::Vec3 side) {
        space.ship().position = space.sector().things[static_cast<size_t>(dock)].mount + side * 3000;
        space.ship().rotation = fl::heading(side * -1.0f);
    }

    bool arrives() {
        space.select(dock);
        space.order(fl::Order::Dock);
        for (int i = 0; i < 24000 && space.current_order() == fl::Order::Dock; ++i) space.step({});
        for (const fl::SpaceEvent& event : space.take_events())
            if (event.type == fl::SpaceEvent::Type::Docked || event.type == fl::SpaceEvent::Type::Jumped) return true;
        return false;
    }
};

}  // namespace

// The rock has no docking point of its own: the order leads to the station on it.
RE_TEST_DATA(data_the_order_to_dock_at_the_rock_of_a_station_leads_to_the_station) {
    for (const fl::Vec3 side : {fl::Vec3{0, 1, 0}, fl::Vec3{0, 0, -1}}) {
        Approach ship(game_dir, "Ku07", "Ku07_02_Asteroid");
        if (ship.dock < 0) return;
        ship.come_from(side);
        check(ship.arrives(), "docked at Ku07_02_Asteroid");
    }
}

// Between two modules it slid to and fro without end (Bw07_02), and stood below the lair, the airlock is on top.
RE_TEST_DATA(data_the_order_to_dock_finds_its_way_round_what_it_stands_against) {
    Approach yard(game_dir, "Bw07", "Bw07_02");
    Approach lair(game_dir, "St02", "St02_lair_enter");
    if (yard.dock < 0 || lair.dock < 0) return;
    yard.come_from({0, 0, 1});
    check(yard.arrives(), "docked at Bw07_02");
    lair.come_from({0, -1, 0});
    check(lair.arrives(), "through the airlock of the lair");
}

// The core of the lair is closed: whoever is in it reaches both airlocks from anywhere, also past its pillars.
RE_TEST_DATA(data_the_order_to_dock_leads_out_of_the_core_of_the_lair) {
    for (const char* airlock : {"St02c_core_enter", "St02c_core_exit"})
        for (const fl::Vec3 at : {fl::Vec3{149, 75, -1202}, fl::Vec3{149, 75, -902}, fl::Vec3{0, 0, 1067}}) {
            Approach ship(game_dir, "St02c", airlock);
            if (ship.dock < 0) return;
            ship.space.ship().position = at;
            check(ship.arrives(), std::string("out through ") + airlock);
        }
}

// Modules lie across both berths: a launched ship that only flies on gets out, without any order.
RE_TEST_DATA(data_a_launch_gets_out_past_the_modules_across_the_berth) {
    const char* const berths[][2] = {{"Ku03", "Ku03_04"}, {"Hi02", "Hi02_02"}};
    for (const auto& berth : berths) {
        Approach ship(game_dir, berth[0], berth[1]);
        if (ship.dock < 0) return;
        ship.space.launch(ship.dock);
        fl::Controls ahead;
        ahead.throttle = 1;
        for (int i = 0; i < 1800; ++i) ship.space.step(ahead);
        const fl::Vec3 mount = ship.space.sector().things[static_cast<size_t>(ship.dock)].launch_mount;
        const float away = fl::length(ship.space.ship().position - mount);
        check(away > 2000, std::string(berth[1]) + " left behind, " + std::to_string(away) + " m");
    }
}

// Without game data: a planet in the way is gone round, a goal inside it has no way.
RE_TEST(way_round_a_planet) {
    fl::Sector sector;
    fl::Thing planet;
    planet.type = "PLANET";
    planet.radius = 1000;
    sector.things.push_back(planet);
    const auto closed = [](int) { return false; };
    const fl::Vec3 from{-2000, 0, 0}, to{2000, 0, 0};
    const std::vector<fl::Vec3> way = fl::way_round(sector, from, to, closed);
    check(way.size() >= 2, "a way with a corner");
    if (way.empty()) return;
    check(fl::length(way.back() - to) < 1, "it ends at the goal");
    fl::Vec3 last = from;
    bool clear = true;
    for (const fl::Vec3 point : way) {
        for (int i = 0; i <= 100; ++i)
            clear &= fl::length(last + (point - last) * (0.01f * static_cast<float>(i))) > 1000;
        last = point;
    }
    check(clear, "past the planet, not through it");
    check(fl::way_round(sector, from, {500, 0, 0}, closed).empty(), "no way into the planet");
    check(fl::way_round(sector, from, to, [](int) { return true; }).size() == 1, "straight on past what is open");
}
