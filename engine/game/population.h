// The ships that fly around the player outside the missions: wings of the factions of the zones appear, fly their way
// and are taken away again when nobody is near them. They fight whom their faction hates. After the original's random
// population (docs/original-population.md); the choices are in game/population_choice.h.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/mission.h"
#include "game/fleet.h"
#include "game/population_choice.h"
#include "game/skirmish.h"
#include "game/space.h"

namespace fl {

// ponytail: fixed; the busiest zones of the game ask for 12 ships around the player, the rest is still under way.
constexpr size_t kMostTraffic = 16;

class Population {
public:
    // `space` and `skirmish` must live as long as this. Throws std::runtime_error if the ships cannot be read.
    Population(const Install& install, Space& space, Skirmish& skirmish);

    // One kTick, after the fight's. A new system, a launch and the end of a trade lane fill the surroundings at once.
    void tick();
    // All of them are gone, and new ones come one wing at a time.
    void clear();
    size_t ships() const;
    std::map<int, LaneRide> riders() const { return fleet_.riders(); }
    const Fleet& fleet() const { return fleet_; }

private:
    struct Wing {
        std::vector<std::string> ships;  // names in the fleet, the first one leads
        std::string shape;
        std::string faction;
        bool provoked = false;  // the player has hit one of them
        Zone area;              // a wing without a path stays in it
        PatrolPath path;        // no points without one
        std::string goal;       // the dock a trader makes for, "" for the others
        Way direction = Way::Onwards;
        double life = 0;  // seconds left while nobody is near
    };
    // How the place of a new wing is chosen.
    struct Occasion {
        Vec3 centre;
        float least = 0, most = 0;  // metres around it
        float path_least = 0;       // the same for a place on a path, from the player
        double life = 0;
    };

    void enter_system();
    bool occasion_to_fill();
    void fill();
    void beat();
    bool bring_wing(const PopulationZone& zone, const Occasion& occasion);
    bool find_place(const PopulationZone& zone, const Occasion& occasion, Wing& wing, Vec3& at);
    bool find_trade(const Occasion& occasion, Wing& wing, Vec3& at);
    bool add_ships(const WingPlan& plan, Wing& wing, Vec3 at);
    void lead(const Wing& wing, const std::vector<Vec3>& way);
    std::vector<Vec3> next_way(const Wing& wing, Vec3 from);
    Vec3 wander_from(const Wing& wing, Vec3 from);
    void go_on(Wing& wing);
    bool grows_old(Wing& wing);
    Viewer viewer() const;
    int ships_around() const;
    // population_fight.cpp
    void hear_hits();
    void look_around();
    void take_sides();
    void count_fight();
    bool fight_is_full(const PopulationZone& zone) const;

    Install install_;
    Space& space_;
    Skirmish& skirmish_;
    FormationShapes shapes_;
    ShipRoster roster_;
    Fleet fleet_;
    SystemPopulation population_;  // of system_
    std::string system_;
    std::vector<Wing> wings_;
    Dice dice_;
    double until_beat_ = 0, until_look_ = 0;
    std::set<int> joined_;  // the fight with the player, by their id in the battle
    bool was_launching_ = false, was_riding_ = false;
};

}  // namespace fl
