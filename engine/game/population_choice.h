// Who appears around the player outside the missions, where and on which way: the choices of the original's random
// population (docs/original-population.md), as pure functions of the data and a dice. game/population.h acts on them.
#pragma once
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "data/loot.h"
#include "data/npc_ships.h"
#include "data/population.h"
#include "data/reputation.h"
#include "game/lane.h"

namespace fl {

// The ship everything is chosen around.
struct Viewer {
    Vec3 position, velocity;
    Vec3 forward{0, 0, -1};
};

// The zones that may bring a wing now, in the order in which they are tried.
struct ZonesHere {
    struct Entry {
        const PopulationZone* zone = nullptr;
        int most = 0;        // so many ships around the player are enough for it
        bool ahead = false;  // still far in front of the player: its ships come around a point there
    };
    std::vector<Entry> zones;
};
ZonesHere zones_here(const SystemPopulation& population, const Viewer& viewer, Dice& dice);
// Metres from a point to a zone, 0 inside.
float distance_to(const Zone& zone, Vec3 point);
// How likely a wing comes in one beat, 0 to 1.
float repop_chance(int most, int ships, double repop_seconds);

// What the factions can send.
struct ShipRoster {
    std::map<std::string, NpcShip> ships;
    std::map<std::string, std::set<std::string>> classes;
    std::map<std::string, Faction> factions;
};

struct WingPlan {
    const PopulationZone* zone = nullptr;
    std::string faction;
    std::string shape;               // of formations.ini
    std::vector<std::string> ships;  // of ShipRoster::ships, the first one leads
    bool trader = false;             // it goes from dock to dock (game/trader_route.h)
};
struct WingRequest {
    const PopulationZone& zone;
    size_t room = 0;  // for so many ships at most
};
// Draws an encounter of the zone, one of its formations and a faction. Nothing if no encounter can bring one.
std::optional<WingPlan> plan_wing(const SystemPopulation& population, const ShipRoster& roster,
                                  const WingRequest& request, Dice& dice);

// The way of a patrol through all zones of one label.
struct PatrolPath {
    std::vector<Vec3> points;
    bool loop = false;

    float length() const;             // of a loop with the way back to its start
    Vec3 at(float along) const;       // metres from the start; beyond the ends the end, on a loop round again
    float nearest(Vec3 point) const;  // the place along it that is closest
    // The points to come from there, up to the end or once around.
    std::vector<Vec3> ahead(float along, Way way) const;
};
PatrolPath patrol_path(const SystemPopulation& population, const std::string& label);
// A place on the path near the player and at least so far from the player. Nothing if there is none.
std::optional<float> place_on_path(const PatrolPath& path, Vec3 player, float least, Dice& dice);

// Any direction, but level rather than steep: the systems are flat.
Vec3 some_direction(Dice& dice);

}  // namespace fl
