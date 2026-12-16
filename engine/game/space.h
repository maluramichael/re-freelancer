// The player's ship in a system: flying by hand, the orders of the original (goto, dock), trade lanes and jumps.
// Time comes in the ticks of the flight model.
#pragma once
#include <string>
#include <vector>

#include "data/flight_stats.h"
#include "data/install.h"
#include "game/flight.h"
#include "game/sector.h"

namespace fl {

constexpr float kLaneSpeed = 2500;  // assumption, like the cruise speed
constexpr float kShipRadius = 12;   // ponytail: the ship collides as a ball, its own hull when fights need it

enum class Order { None, Goto, Dock, Lane };

struct SpaceEvent {
    enum class Type { Docked, Jumped, LaneEntered, LaneLeft };
    Type type = Type::Docked;
    std::string name;  // the base, the system or the ring
};

enum class Way { Onwards, Back };  // along next_ring or prev_ring

class Space {
public:
    Space(const Install& install, const FlightStats& stats);

    void enter(const std::string& system);
    // Puts the ship in front of the dock of that thing, nose away from it.
    void undock(int thing);

    // One tick with what the player holds; an order takes over until the player steers.
    void step(const Controls& player);

    void select(int thing);      // -1 for none
    void select_next(int step);  // through the things that can be a target, nearest first
    void order(Order order);     // Goto or Dock at the target, None to stop

    const Sector& sector() const { return sector_; }
    const ShipState& ship() const { return ship_; }
    ShipState& ship() { return ship_; }  // for developer jumps and tests
    const FlightStats& stats() const { return stats_; }
    Order current_order() const { return order_; }
    int target() const { return target_; }
    double time() const { return static_cast<double>(ticks_) * kTick; }
    std::vector<SpaceEvent> take_events();

private:
    Controls steer();
    Vec3 around_obstacles(Vec3 goal) const;
    void collisions();
    void arrive();
    void jump(const SystemObject& gate);
    void start_lane(int ring);
    void ride();
    int ring_after(int ring, Way way) const;

    Install install_;
    FlightStats stats_;
    Sector sector_;
    ShipState ship_;
    Order order_ = Order::None;
    int target_ = -1;
    int leaving_ = -1;    // no collision with it until the ship is clear
    bool final_ = false;  // last straight leg into a dock
    int ring_ = -1;       // the ring of the lane flown to
    Way way_ = Way::Onwards;
    long long ticks_ = 0;
    std::vector<SpaceEvent> events_;
};

}  // namespace fl
