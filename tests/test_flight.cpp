// Flight: the model against the numbers of the starting ship, and the autopilot from base to base.
#include <cstdio>
#include <string>

#include "data/flight_stats.h"
#include "data/install.h"
#include "game/flight.h"
#include "game/pilot.h"
#include "game/space.h"
#include "re/test.h"

using re::test::check;

namespace {

void hold(fl::ShipState& ship, const fl::Controls& controls, double seconds) {
    const fl::FlightStats stats;
    for (int i = 0; i < static_cast<int>(seconds / fl::kTick); ++i) fl::fly(ship, controls, stats);
}

struct Trip {
    double seconds = 0;
    int lanes = 0, jumps = 0;
    bool docked = false;
};

// From the dock of one base to the dock of another, only with what the autopilot is allowed to do.
Trip travel(const fl::Install& install, fl::Space& space, const std::string& base) {
    fl::Pilot pilot(install, base);
    Trip trip;
    const double start = space.time();
    while (!trip.docked && space.time() - start < 1800) {
        pilot.think(space);
        space.step({});
        for (const fl::SpaceEvent& event : space.take_events()) {
            std::printf("     %7.1f s event %d %s\n", space.time() - start, static_cast<int>(event.type),
                        event.name.c_str());
            trip.lanes += event.type == fl::SpaceEvent::Type::LaneEntered ? 1 : 0;
            trip.jumps += event.type == fl::SpaceEvent::Type::Jumped ? 1 : 0;
            trip.docked = event.type == fl::SpaceEvent::Type::Docked && event.name == base;
        }
    }
    trip.seconds = space.time() - start;
    const fl::Vec3 at = space.ship().position;
    const int target = space.target();
    std::printf("     to %s: docked %d after %.0f s, at %.0f %.0f %.0f, target %s\n", base.c_str(), trip.docked,
                trip.seconds, at.x, at.y, at.z,
                target < 0 ? "-" : space.sector().things[static_cast<size_t>(target)].object.nickname.c_str());
    return trip;
}

}  // namespace

RE_TEST(flight_speeds_of_the_starting_ship) {
    fl::ShipState ship;
    fl::Controls full;
    full.throttle = 1;
    hold(ship, full, 5);
    check(std::fabs(fl::length(ship.velocity) - 80) < 1, "80 m/s with engine alone");
    check(ship.position.z < -300 && std::fabs(ship.position.x) < 1, "the nose points along -Z");
    full.thruster = true;
    hold(ship, full, 3);
    check(std::fabs(fl::length(ship.velocity) - 200) < 2, "200 m/s with the thruster");
    fl::Controls cruise;
    cruise.toggle_cruise = true;
    hold(ship, cruise, fl::kTick * 1.5f);
    hold(ship, {}, 10);
    check(std::fabs(fl::length(ship.velocity) - fl::kCruiseSpeed) < 3, "cruise speed after charging");
}

RE_TEST(flight_turns_the_way_of_the_stick) {
    fl::ShipState ship;
    fl::Controls right;
    right.yaw = 1;
    hold(ship, right, 0.5f);
    check(fl::forward_of(ship).x > 0.3f, "yaw turns right");
    fl::ShipState other;
    fl::Controls up;
    up.pitch = 1;
    hold(other, up, 0.5f);
    check(fl::forward_of(other).y > 0.3f, "pitch lifts the nose");
}

// A dock whose base will not have the player answers the order with a refusal; a lock of a mission stays silent.
RE_TEST(space_refuses_a_hostile_dock) {
    fl::Space space(fl::Install{}, fl::FlightStats{});
    space.add_dock("Here_Dock", "Here_Base", {0, 0, -2000});
    space.select(0);
    space.refuse_docks({"here_dock"});
    space.order(fl::Order::Dock);
    const std::vector<fl::SpaceEvent> refused = space.take_events();
    check(space.current_order() == fl::Order::None, "no order to a base that refuses");
    check(refused.size() == 1 && refused[0].type == fl::SpaceEvent::Type::Refused && refused[0].name == "Here_Base",
          "and the base is named");
    space.order(fl::Order::Goto);
    check(space.current_order() == fl::Order::Goto, "one may still fly there");
    space.take_events();
    space.permits().locked.insert("here_dock");
    space.order(fl::Order::Dock);
    check(space.current_order() == fl::Order::None && space.take_events().empty(), "locked, no word of the standings");
    space.permits().locked.clear();
    space.refuse_docks({});
    space.order(fl::Order::Dock);
    check(space.current_order() == fl::Order::Dock, "admitted again");
}

RE_TEST_DATA(data_autopilot_flies_from_base_to_base) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FlightStats stats = fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout");
    check(stats.drag == 600 && stats.boost == 72000 && stats.thrust == 48000, "values of the starting ship");

    fl::Space space(install, stats);
    space.enter("Li01");
    const int start = space.sector().find_base("Li01_01_Base");
    check(start >= 0, "Planet Manhattan has a dock");
    space.undock(start);

    const Trip first = travel(install, space, "Li01_02_Base");
    check(first.docked && first.seconds < 600, "Manhattan to the second planet");
    space.undock(space.sector().find_base("Li01_02_Base"));
    const Trip other = travel(install, space, "Br01_01_Base");
    check(other.docked && other.jumps >= 1, "through jump gates to New London");
}

// From the south-west a shipyard that cannot be targeted lies before the Missouri.
RE_TEST_DATA(data_the_order_to_dock_gets_past_the_shipyard) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Space space(install, fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout"));
    space.enter("Li01");
    const int missouri = space.sector().find("Li01_03"), shipyard = space.sector().find("Li01_07_shipyard2");
    check(missouri >= 0 && shipyard >= 0, "both are in New York");
    const fl::Vec3 dock = space.sector().things[static_cast<size_t>(missouri)].mount;
    const fl::Vec3 between = space.sector().things[static_cast<size_t>(shipyard)].object.position;
    const fl::Vec3 away = fl::normalize(between - dock);
    space.ship().position = between + away * 3000;
    space.ship().rotation = fl::heading(away * -1.0f);
    space.select(missouri);
    space.order(fl::Order::Dock);
    for (int i = 0; i < 18000 && space.current_order() == fl::Order::Dock; ++i) space.step({});
    bool docked = false;
    for (const fl::SpaceEvent& event : space.take_events()) docked |= event.type == fl::SpaceEvent::Type::Docked;
    check(docked, "docked at the Missouri");
}

// Docks that were not reached from these sides: parts of the station across both berths (Ku03_04, Hi02_02), a ship
// behind the station that flew the last leg through it (Li04_05), a module beside the way in (Br01_02).
RE_TEST_DATA(data_the_order_to_dock_gets_into_docks_behind_their_own_station) {
    struct Case {
        const char *system = "", *dock = "";
        fl::Vec3 side;
    };
    const Case cases[] = {{"Ku03", "Ku03_04", {1, 0, 0}},
                          {"Hi02", "Hi02_02", {1, 0, 0}},
                          {"Li04", "Li04_05", {1, 0, 0}},
                          {"Br01", "Br01_02", {-1, 0, 0}}};
    const fl::Install install = fl::open_install(game_dir);
    const fl::FlightStats stats = fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout");
    for (const Case& c : cases) {
        fl::Space space(install, stats);
        space.enter(c.system);
        const int dock = space.sector().find(c.dock);
        check(dock >= 0, std::string(c.dock) + " is there");
        if (dock < 0) continue;
        space.ship().position = space.sector().things[static_cast<size_t>(dock)].mount + c.side * 3000;
        space.ship().rotation = fl::heading(c.side * -1.0f);
        space.select(dock);
        space.order(fl::Order::Dock);
        for (int i = 0; i < 24000 && space.current_order() == fl::Order::Dock; ++i) space.step({});
        bool docked = false;
        for (const fl::SpaceEvent& event : space.take_events()) docked |= event.type == fl::SpaceEvent::Type::Docked;
        check(docked, std::string("docked at ") + c.dock);
    }
}

// A mission locks the maneuver under way (M09 does at the arch and never unlocks): docked, the ship takes orders again.
RE_TEST_DATA(data_a_locked_dock_order_ends_with_the_dock) {
    fl::Space space(fl::open_install(game_dir),
                    fl::load_flight_stats(fl::open_install(game_dir), "ge_fighter", "msn_playerloadout"));
    space.enter("Li01");
    const int base = space.sector().find_base("Li01_01_Base");
    space.undock(base);
    space.select(base);
    space.order(fl::Order::Dock);
    space.permits().maneuvers_locked = true;
    for (int i = 0; i < 6000 && space.current_order() == fl::Order::Dock; ++i) space.step({});
    check(space.current_order() == fl::Order::None && !space.permits().maneuvers_locked, "docked and free again");
}
