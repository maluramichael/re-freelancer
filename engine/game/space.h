// The player's ship in a system: flying by hand, the orders of the original (goto, dock), trade lanes and jumps.
// Time comes in the ticks of the flight model.
#pragma once
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/text.h"
#include "data/flight_stats.h"
#include "data/install.h"
#include "game/flight.h"
#include "game/lane.h"
#include "game/permits.h"
#include "game/sector.h"

namespace fl {

class Archive;

constexpr float kDockApproach = 500;  // where the straight leg into a dock begins

enum class Order { None, Goto, Dock, Lane };

struct SpaceEvent {
    enum class Type { Docked, Jumped, LaneEntered, LanePassed, LaneLeft, Ordered, Refused };
    Type type = Type::Docked;
    std::string name;           // the base (also the refusing one), the system, the ring or the target of an order
    std::string next;           // of a lane: the ring flown to; LaneLeft: the ring got on at; Jumped: the system left
    Order order = Order::None;  // of Ordered
};

// Where the ship was, to go back there (F5 and F9 of the developer).
struct FlightSnapshot {
    bool taken = false;
    std::string system;
    ShipState ship;
    int target = -1;
};

class Space {
public:
    Space(Install install, const FlightStats& stats);

    void enter(const std::string& system);
    void enter(Sector sector);
    // Puts the ship in front of the dock of that thing, nose away from it.
    void undock(int thing);
    // The same out of a base one has been at: the ship is being launched for a few seconds.
    void launch(int thing);
    // Being launched, or on the last stretch into a base: the original shows its bars then and the player has neither
    // the ship nor its guns.
    bool launching_or_docking() const { return launching() || docking(); }
    bool docking() const;
    // How black the picture is at the end of a docking, 0 to 1.
    float darkness() const;
    // Where the camera stands that watches this, if the base has one.
    std::optional<Vec3> port_camera() const;

    // System, ship, order and what the mission forbade, written or read back. The clock goes on. Not the whole: the
    // sector holds what was read from the files.
    void io(Archive& a);

    // One tick with what the player holds; an order takes over until the player steers.
    void step(const Controls& player);

    // A base the mission makes in this system (see add_dock of the sector); nothing if the base has a dock already.
    void add_dock(const SystemObject& object);
    // While the ship is docking neither its target nor its order can be changed.
    void select(int thing);      // -1 for none
    void select_next(int step);  // through the things that can be a target, nearest first
    void order(Order order);     // Goto or Dock at the target, None to stop
    // Docks that answer the order to dock with a refusal, lower case. No part of Permits: a mission saves those.
    void refuse_docks(std::set<std::string> nicknames) { refused_ = std::move(nicknames); }
    void put(const ShipState& ship);  // somewhere else, whatever it was doing
    void hold();                      // no order, engines back: the ship comes to a rest
    // Gets on the lane beside somebody who does. false while an order cannot be changed.
    bool join(const LaneRide& ride);

    Permits& permits() { return permits_; }
    const Permits& permits() const { return permits_; }
    void break_ring(const std::string& nickname) { broken_.insert(lower(nickname)); }
    // What a mission forbade or broke is as at the start again.
    void clear_rules() {
        permits_ = Permits();
        broken_.clear();
    }
    const BrokenRings& broken_rings() const { return broken_; }
    const LaneRide& ride() const { return ride_; }  // while the order is Lane

    const Sector& sector() const { return sector_; }
    const ShipState& ship() const { return ship_; }
    ShipState& ship() { return ship_; }  // for developer jumps and tests
    const FlightStats& stats() const { return stats_; }
    void set_stats(const FlightStats& stats) { stats_ = stats; }  // the ship was refitted
    Order current_order() const { return order_; }
    int target() const { return target_; }
    // Its door is open for the player: they are close with the order to dock there, or have just come out.
    bool lets_through(int thing) const;
    bool comes_from(int thing) const { return thing >= 0 && thing == leaving_; }
    const SystemObject& last_gate() const { return last_gate_; }  // of the last jump
    double time() const { return static_cast<double>(ticks_) * kTick; }
    std::vector<SpaceEvent> take_events();
    // A dock a mission puts into the sector: it has no model, a ship docks at its place. Once only per name.
    void add_dock(const std::string& nickname, const std::string& base, Vec3 position);
    // The one place in space a job leads to: a target without a body. It is chosen when it appears and nothing else is.
    void set_waypoint(Vec3 position);
    void clear_waypoint();

private:
    // What the ship was pushed out of in a tick.
    struct Contact {
        Vec3 off;        // away from it
        int thing = -1;  // -1 for a rock
        bool touched = false;
    };

    bool launching() const { return time() < launch_.ends; }
    void slide_out();
    bool belongs_to(int thing, int dock) const;
    int door_of(int thing) const;
    Controls steer();
    Vec3 next_goal(const Thing& to);  // the point steer() heads for: a detour, out wide, the dock or the thing
    Vec3 around_obstacles(Vec3 goal) const;
    // space_dock.cpp
    Vec3 dock_goal(const Thing& to);
    bool rising() const;
    void rise(const Controls& controls);
    void begin_fly_on(const Thing& to);
    void fly_on();
    void land();
    Contact collisions();
    void go_around(const Contact& contact);
    bool goes_around(const Contact& contact);
    bool plan_way();
    void forget_obstacle();
    void arrive();
    void jump(const SystemObject& gate);
    void start_lane(int ring);
    bool ride_ends_at(const LaneRide& ride) const;
    void go_on();
    const std::string& nickname(int thing) const { return sector_.things[static_cast<size_t>(thing)].object.nickname; }

    Install install_;
    FlightStats stats_;
    Sector sector_;
    ShipState ship_;
    Order order_ = Order::None;
    int target_ = -1;
    int leaving_ = -1;    // no collision with it until the ship is clear
    bool final_ = false;  // last straight leg into a dock
    bool detouring_ = false;
    Vec3 detour_;            // while detouring: flown to before the order goes on
    std::vector<Vec3> way_;  // round everything to the start of the last leg, the next point last
    int stopped_by_ = -1;    // the thing that made it detour: gone round from then on
    Vec3 stood_at_;          // where it last moved on from
    int stood_ = 0;          // ticks against something since then, with the order on
    Vec3 rubbed_at_;         // the same for a ship that slides to and fro, over a longer stretch and time
    int rubbed_ = 0;
    bool wide_ = false;  // the dock is approached from far out on its axis
    int tries_ = 0;      // detours of this order
    LaneRide ride_;
    Permits permits_;
    std::set<std::string> refused_;
    BrokenRings broken_;
    SystemObject last_gate_;
    long long ticks_ = 0;
    struct Launch {
        double ends = 0;
        Vec3 goal, way;  // where the ship is let go, and the way it flies there
        std::optional<Vec3> camera;
    } launch_;
    struct FlyOn {
        bool under_way = false;
        int ticks = 0;         // since the dock was reached
        float entered_at = 0;  // the speed then
        Vec3 way;
    } fly_on_;
    std::vector<SpaceEvent> events_;
};

}  // namespace fl
