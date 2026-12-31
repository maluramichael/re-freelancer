// The ships of a running mission: who they are in the battle, how they see each other, and how their computer pilots
// carry out order lists, hold formation, ride trade lanes and fight. What the orders mean is partly assumed
// (docs/formate.md). All names are the mission's; "Player" is the player's ship.
#pragma once
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/mission_world.h"
#include "game/skirmish.h"
#include "game/space.h"

namespace fl {

class Archive;

class Fleet {
public:
    // All of them must live as long as this.
    Fleet(Space& space, Skirmish& skirmish, const FormationShapes& shapes)
        : space_(space), skirmish_(skirmish), shapes_(shapes) {}

    // Puts the ship into the battle, replacing one of that name. Throws std::runtime_error for an unknown ship.
    void add(const MissionSpawn& spawn, const ShipState& state);
    // A destructible solar: it stays where it is and fires its turrets. Does nothing for one that is not.
    void add_solar(const MissionSpawn& spawn, const ShipState& state);
    void remove(const std::string& name);
    void clear();  // all ships and everything said about them
    // The ships and their orders, written or read back (the battle is the skirmish's to keep).
    void io(Archive& a);

    int id(const std::string& name) const;  // in the battle, 0 if there is no such ship
    std::string name(int id) const;         // "" if it is not one of these
    const Fighter* fighter(const std::string& name) const;
    std::vector<std::string> names() const;
    const std::set<std::string>& marked() const { return marked_; }  // mission targets, lower case

    void give(const std::string& name, const MissionOrderList& orders);
    bool finished(const std::string& name) const;  // it has carried out all of its orders, or never had any
    // The ships of the order join the player in the shape (a list given to the player says who).
    void follow_player(const MissionOrder& order);
    void set_state(const std::string& name, const ShipState& state);
    // How `of` sees `toward`, also for ships still to come.
    void set_attitude(const std::string& of, const std::string& toward, float attitude);
    // See Battle::protect; also for a ship still to come.
    void protect(const std::string& name, float floor, bool player_passes);
    void heal(const std::string& name, float share);
    void cloak(const std::string& name, bool on);
    void expire(const std::string& name, double seconds);  // it vanishes then
    void kill(const std::string& name, double seconds);    // it blows up then
    void mark(const std::string& name, bool on);
    void clamp_attackers(int most) { most_attackers_ = most; }  // of the player, see Battle
    void prioritize(const std::string& name, bool always);      // true: does not stop to fight
    // The ship was hit: one that waits (an order of Delay) takes up the fight.
    void provoke(const std::string& name);
    // The lane a ship is riding.
    bool riding(const std::string& name, LaneRide& ride) const;
    std::map<int, LaneRide> riders() const;  // all but the player, by their id in the battle

    // One kTick of the orders. What happens is added: lanes entered and left, ships blown up.
    void step(std::vector<MissionEvent>& events);

private:
    struct Member {
        std::string name;
        int id = 0;
        bool warrior = false;
        bool solar = false;  // does not fly
        std::vector<MissionOrder> orders;
        size_t at = 0;     // the order under way
        size_t point = 0;  // the step on the curve of a spline
        double until = -1;
        std::string leader;  // "" none
        Vec3 offset;         // in the leader's axes
        bool riding = false;
        LaneRide ride;
        bool leader_rode = false;
        bool always = false;    // does not stop to fight
        bool engaged = false;   // fighting now
        bool provoked = false;  // was hit since its orders were given
        bool ordered = false;   // has been given an order list
        float leash = 0;        // stays this close to the anchor, 0 without
        Vec3 anchor;
        std::string anchor_name;
        double gone_at = -1;
        double blown_at = -1;
        void io(Archive& a);
    };

    Member* member(const std::string& name);
    const Member* member(const std::string& name) const;
    void settle(Member& own, const MissionSpawn& spawn);
    void apply_attitude(const std::string& of, const std::string& toward, float attitude);
    bool position(const std::string& name, Vec3& out) const;
    bool leaves(const Member& own, const Fighter* fighter, std::vector<MissionEvent>& events) const;
    void fly_member(Member& own, std::vector<MissionEvent>& events);
    void ride(Member& own, std::vector<MissionEvent>& events);
    void follow_lane(Member& own, std::vector<MissionEvent>& events);
    void board(Member& own, const LaneRide& ride, std::vector<MissionEvent>& events);
    bool engage(Member& own, const Fighter& fighter);
    bool within_reach(const Member& own, const Fighter& fighter, const Fighter& enemy) const;
    bool waits(const Member& own) const;
    void run_orders(Member& own, std::vector<MissionEvent>& events);
    bool carry_out(Member& own, const MissionOrder& order, std::vector<MissionEvent>& events);
    bool head_for(Member& own, Vec3 point, const MissionOrder& order);
    bool follow_spline(Member& own, const MissionOrder& order);
    bool dock(Member& own, const MissionOrder& order, std::vector<MissionEvent>& events);
    void form(Member& own, const MissionOrder& order);
    void give_to_player(const MissionOrderList& orders);
    void leave_formation(Member& own);
    const std::string& ring_name(int thing) const;

    Space& space_;
    Skirmish& skirmish_;
    const FormationShapes& shapes_;
    std::map<std::string, Member> members_;                           // by name in lower case
    std::map<std::pair<std::string, std::string>, float> attitudes_;  // of, toward
    std::map<std::string, std::pair<float, bool>> protected_;         // floor, player passes
    std::set<std::string> marked_;
    std::vector<std::string> docked_;  // gone into a dock in this step
    double time_ = 0;
    int most_attackers_ = kUsualAttackers;
};

}  // namespace fl
