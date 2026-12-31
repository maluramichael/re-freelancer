#include "game/population.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <utility>

#include "core/archive.h"
#include "core/text.h"
#include "game/trader_route.h"
#include "game/way_round.h"

namespace fl {
namespace {

// All from docs/original-population.md, content.dll.
constexpr double kBeat = 3;                               // 0x06f5a550, seconds between two chances
constexpr float kAppearLeast = 2500, kAppearMost = 2550;  // 0x06f64800, on a beat
constexpr float kFillLeast = 100, kFillMost = 1875;       // and when the surroundings are filled
constexpr float kFillPath = 200;                          // the same for a place on a path
constexpr float kClear = 200;                             // from every object
constexpr float kTradeReach = 4000;                       // assumed: traders start at a dock this close to the player
constexpr float kAheadCentre = 5000;                      // 0x06f5b690, of a zone far in front
constexpr float kCounted = 3750;                          // 0x06f67440, ships this close count for density
constexpr float kNearBy = 2500, kInSight = 4000;          // 0x06f73bf0
constexpr float kSightCosine = 0.8192f;                   // 35 degrees
constexpr double kLongevity = 24, kNewLife = 2 * kLongevity, kFilledLife = 76;  // 0x06ef4780
constexpr float kMostAging = 15, kAgingPerMetre = 0.01f;                        // 0x06f73bf0
constexpr float kWanderLeast = 1500, kWanderMost = 3000;                        // 0x06f0b410
constexpr float kWanderShortest = 100;
constexpr int kTries = 16;            // points per distance
constexpr float kArrived = 500;       // 0x06f0b410
constexpr float kPastTheRing = 1200;  // 0x06f5aee0
// Assumed: where the player is a few seconds later, how long the original looks ahead is not worked out.
constexpr float kLookAhead = 5;
constexpr float kSpeed = 80;  // assumed: a new ship comes with the speed of the usual engines

std::string slot_name(size_t slot) {
    return "traffic_" + std::to_string(slot);
}

bool none_open(int) {
    return false;
}

MissionNpc npc_of(const NpcShip& ship, const std::string& name, const std::string& faction) {
    MissionNpc npc;
    npc.nickname = npc.arch = name;
    npc.affiliation = faction;
    npc.ship = ship.arch;
    npc.loadout = ship.loadout;
    npc.pilot = ship.pilot;
    npc.fighter = std::any_of(ship.kinds.begin(), ship.kinds.end(),
                              [](const std::string& kind) { return kind.rfind("class_fighter", 0) == 0; });
    return npc;
}

}  // namespace

Population::Population(const Install& install, Space& space, Skirmish& skirmish)
    : install_(install),
      space_(space),
      skirmish_(skirmish),
      shapes_(load_formation_shapes(install)),
      roster_{load_npc_ships(install), load_ship_classes(install), skirmish.factions().groups},
      fleet_(space, skirmish, shapes_) {}

size_t Population::ships() const {
    return fleet_.names().size();
}

void Population::clear() {
    fleet_.clear();
    wings_.clear();
    joined_.clear();
    was_launching_ = was_riding_ = false;
    if (!same_name(system_, space_.sector().system)) enter_system();
}

// The dice start anew with every system: the same flight meets the same ships.
void Population::enter_system() {
    fleet_.clear();
    wings_.clear();
    joined_.clear();
    population_ = {};
    system_ = space_.sector().system;
    const std::string seed = lower(system_) + "/" + std::to_string(space_.time());
    dice_ = Dice(checksum(reinterpret_cast<const std::uint8_t*>(seed.data()), seed.size()));
    until_beat_ = dice_.next() * kBeat;
    try {
        population_ = load_population(install_, system_);
    } catch (const std::exception& error) {
        std::printf("traffic: %s\n", error.what());
    }
}

Viewer Population::viewer() const {
    const ShipState& ship = space_.ship();
    return {ship.position, ship.velocity, transform_direction(ship.rotation, {0, 0, -1})};
}

int Population::ships_around() const {
    int count = 0;
    for (const Wing& wing : wings_)
        for (const std::string& name : wing.ships) {
            const Fighter* ship = fleet_.fighter(name);
            if (ship && length(ship->ship.position - space_.ship().position) <= kCounted) ++count;
        }
    return count;
}

// A launch, the arrival in a system and the end of a trade lane (0x06f5c3f0).
bool Population::occasion_to_fill() {
    const bool arrived = !same_name(system_, space_.sector().system);
    if (arrived) enter_system();
    const bool launching = space_.launching_or_docking() && !space_.docking();
    const bool riding = space_.current_order() == Order::Lane;
    const bool due = arrived || (launching && !was_launching_) || (was_riding_ && !riding);
    was_launching_ = launching;
    was_riding_ = riding;
    return due;
}

void Population::tick() {
    const bool due = occasion_to_fill();
    hear_hits();
    look_around();
    std::vector<MissionEvent> events;  // of a mission, nobody asks here
    fleet_.step(events);
    for (size_t i = wings_.size(); i-- > 0;) {
        go_on(wings_[i]);
        if (!grows_old(wings_[i])) continue;
        for (const std::string& name : wings_[i].ships) fleet_.remove(name);
        wings_.erase(wings_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (due) fill();
    until_beat_ -= kTick;
    if (until_beat_ > 0) return;
    until_beat_ += kBeat;
    if (!was_riding_) beat();
}

// At most one new wing (0x06f5b690).
void Population::beat() {
    const Viewer player = viewer();
    const int around = ships_around();
    const Vec3 soon = player.position + player.velocity * kLookAhead;
    for (const ZonesHere::Entry& here : zones_here(population_, player, dice_).zones) {
        if (dice_.next() >= repop_chance(here.most, around, here.zone->repop_seconds)) continue;
        const Vec3 centre = here.ahead ? player.position + player.forward * kAheadCentre : soon;
        if (bring_wing(*here.zone, {centre, kAppearLeast, kAppearMost, kAppearLeast, kNewLife})) return;
    }
}

// Wings until there are as many ships as the zones ask for (0x06f5beb0). A zone with a shorter repop_time gets more.
void Population::fill() {
    const Viewer player = viewer();
    std::vector<ZonesHere::Entry> zones = zones_here(population_, player, dice_).zones;
    zones.erase(std::remove_if(zones.begin(), zones.end(), [](const auto& entry) { return entry.ahead; }), zones.end());
    const Vec3 centre = was_launching_ ? player.position : player.position + player.forward * kPastTheRing;
    double life = kFilledLife;
    for (int tries = 0; tries < kTries && !zones.empty() && ships_around() < zones.front().most; ++tries) {
        double all = 0;
        for (const auto& entry : zones) all += 1 / std::max(1.0, entry.zone->repop_seconds);
        double left = dice_.next() * all;
        size_t chosen = 0;
        while (chosen + 1 < zones.size() && (left -= 1 / std::max(1.0, zones[chosen].zone->repop_seconds)) > 0)
            ++chosen;
        if (bring_wing(*zones[chosen].zone, {centre, kFillLeast, kFillMost, kFillPath, life})) life = kNewLife;
    }
}

bool Population::bring_wing(const PopulationZone& zone, const Occasion& occasion) {
    if (fight_is_full(zone)) return false;
    const size_t flying = ships();
    if (flying >= kMostTraffic) return false;
    const std::optional<WingPlan> plan = plan_wing(population_, roster_, {zone, kMostTraffic - flying}, dice_);
    if (!plan) return false;
    Wing wing;
    wing.shape = shapes_.count(lower(plan->shape)) ? lower(plan->shape) : "fighter_basic";
    wing.faction = plan->faction;
    wing.area = zone.shape;
    wing.life = occasion.life;
    Vec3 at;
    // A trader without two docks here flies the path of its zone like a patrol; without a path it does not come.
    const bool trading = plan->trader && find_trade(occasion, wing, at);
    if (!trading && ((plan->trader && zone.path.empty()) || !find_place(zone, occasion, wing, at))) return false;
    if (!add_ships(*plan, wing, at)) return false;
    wings_.push_back(std::move(wing));
    take_sides();
    return true;
}

bool Population::find_trade(const Occasion& occasion, Wing& wing, Vec3& at) {
    const TradeRequest request{space_.ship().position, occasion.path_least, kTradeReach, kClear};
    const std::optional<TradeRun> run = choose_trade(space_.sector(), request, dice_);
    if (!run) return false;
    wing.goal = space_.sector().things[static_cast<size_t>(run->goal)].object.nickname;
    at = run->start;
    return true;
}

// ponytail: they all come out of free space ("cruise"). The original also lets them launch from stations and docking
// rings ("object_...") and leave trade lanes.
bool Population::find_place(const PopulationZone& zone, const Occasion& occasion, Wing& wing, Vec3& at) {
    const Vec3 player = space_.ship().position;
    if (!zone.path.empty()) {
        wing.path = patrol_path(population_, zone.path[0]);
        wing.direction = dice_.next() < 0.5f ? Way::Onwards : Way::Back;
        const std::optional<float> along = place_on_path(wing.path, player, occasion.path_least, dice_);
        if (!along) return false;
        at = wing.path.at(*along);
        return clear_of_things(space_.sector(), at, kClear);
    }
    for (int i = 0; i < kTries; ++i) {
        at = occasion.centre +
             some_direction(dice_) * (occasion.least + dice_.next() * (occasion.most - occasion.least));
        if (zone.shape.depth(at) < 1 && length(at - player) >= occasion.least &&
            clear_of_things(space_.sector(), at, kClear))
            return true;
    }
    return false;
}

bool Population::add_ships(const WingPlan& plan, Wing& wing, Vec3 at) {
    const std::vector<Vec3>& shape = shapes_.at(wing.shape);
    const std::vector<Vec3> way = next_way(wing, at);
    ShipState state;
    if (!way.empty() && length(way.front() - at) > 1) state.rotation = heading(way.front() - at);
    state.velocity = transform_direction(state.rotation, {0, 0, -kSpeed});
    state.throttle = 1;  // or it comes to a rest while the cruise engine charges
    try {
        skirmish_.join(space_);  // before the first ship: the fleet asks for the id of the player
        for (size_t slot = 0, i = 0; i < std::min(plan.ships.size(), shape.size()); ++slot) {
            if (fleet_.id(slot_name(slot))) continue;
            const MissionNpc npc = npc_of(roster_.ships.at(plan.ships[i]), plan.ships[i], plan.faction);
            MissionSpawn spawn;
            spawn.nickname = slot_name(slot);  // used again and again: the fleet does not forget how names stand
            spawn.npc = &npc;
            state.position = at + transform_direction(state.rotation, shape[i] - shape[0]);
            fleet_.add(spawn, state);
            wing.ships.push_back(spawn.nickname);
            ++i;
        }
    } catch (const std::exception& error) {
        std::printf("traffic: %s\n", error.what());
        for (const std::string& name : wing.ships) fleet_.remove(name);
        return false;
    }
    lead(wing, way);
    return true;
}

// The first ship gets the way, the others follow it. A trader docks where its way says: a ring of a lane, then the
// base.
void Population::lead(const Wing& wing, const std::vector<Vec3>& way) {
    MissionOrderList list;
    MissionOrder form;
    form.kind = MissionOrderKind::MakeFormation;
    form.target = wing.shape;
    form.names.assign(wing.ships.begin() + 1, wing.ships.end());
    list.orders.push_back(form);
    if (!wing.goal.empty()) {
        const Vec3 from = fleet_.fighter(wing.ships.front())->ship.position;
        for (const MissionOrder& order : trade_orders(space_.sector(), from, space_.sector().find(wing.goal)))
            list.orders.push_back(order);
        fleet_.give(wing.ships.front(), list);
        return;
    }
    for (const Vec3 point : way) {
        MissionOrder leg;
        leg.kind = MissionOrderKind::GotoPoint;
        leg.travel = wing.path.points.empty() ? "goto_no_cruise" : "goto_cruise";  // assumed
        leg.points = {point};
        leg.range = kArrived;
        list.orders.push_back(leg);
    }
    fleet_.give(wing.ships.front(), list);
}

// ponytail: the original's patrols dock at an object of the path, wait there and go back (0x06f0af40); these turn
// round at the end of the path.
std::vector<Vec3> Population::next_way(const Wing& wing, Vec3 from) {
    if (!wing.goal.empty()) {
        std::vector<Vec3> marks;
        const Sector& sector = space_.sector();
        for (const MissionOrder& order : trade_orders(sector, from, sector.find(wing.goal)))
            marks.push_back(sector.things[static_cast<size_t>(sector.find(order.target))].object.position);
        return marks;
    }
    if (wing.path.points.empty()) return {wander_from(wing, from)};
    return wing.path.ahead(wing.path.nearest(from), wing.direction);
}

// One of the points around the ship that lie in the zone with a free way there, nearer ones if there is none; at last
// towards the middle of the zone (0x06f0b410).
Vec3 Population::wander_from(const Wing& wing, Vec3 from) {
    for (float share = 1; kWanderLeast * share >= kWanderShortest; share /= 2)
        for (int i = 0; i < kTries; ++i) {
            const float away = kWanderLeast + dice_.next() * (kWanderMost - kWanderLeast);
            const Vec3 point = from + some_direction(dice_) * (away * share);
            if (wing.area.depth(point) < 1 && way_is_free(space_.sector(), from, point, none_open)) return point;
        }
    return wing.area.position;
}

// Who is gone leaves the wing, the next ship leads then; at the end of the way comes another one.
void Population::go_on(Wing& wing) {
    const std::string leader = wing.ships.empty() ? std::string() : wing.ships.front();
    wing.ships.erase(std::remove_if(wing.ships.begin(), wing.ships.end(),
                                    [this](const std::string& name) { return fleet_.id(name) == 0; }),
                     wing.ships.end());
    if (wing.ships.empty()) return;
    const Fighter* first = fleet_.fighter(wing.ships.front());
    const bool there = wing.ships.front() == leader;
    if (!first || (there && !fleet_.finished(leader))) return;
    // Who takes over a lane ride gets its way when it is out of the lane.
    LaneRide ride;
    if (fleet_.riding(wing.ships.front(), ride)) return;
    if (there && !wing.path.loop) wing.direction = wing.direction == Way::Back ? Way::Onwards : Way::Back;
    lead(wing, next_way(wing, first->ship.position));
}

// true when its time is over. A wing has one clock, of the ship nearest to the player. The original takes the leader,
// which fights along there; here a leading freighter flies on, and its fighters would vanish in the middle of a fight.
// It stands still near the player and in front of the player's nose, in a trade lane, and for the ship the player has
// as a target (0x06f73bf0, 0x06f73fa0).
bool Population::grows_old(Wing& wing) {
    if (wing.ships.empty()) return true;
    const Viewer player = viewer();
    Vec3 way;
    float away = std::numeric_limits<float>::max();
    for (const std::string& name : wing.ships) {
        const Fighter* ship = fleet_.fighter(name);
        if (!ship || length(ship->ship.position - player.position) >= away) continue;
        way = ship->ship.position - player.position;
        away = length(way);
    }
    if (away == std::numeric_limits<float>::max()) return true;
    const bool in_sight = away <= kInSight && dot(way, player.forward) >= away * kSightCosine;
    LaneRide ride;
    if (away <= kNearBy || in_sight || fleet_.riding(wing.ships.front(), ride)) {
        wing.life = std::max(wing.life, kLongevity);
        return false;
    }
    wing.life -= std::min(1 + kAgingPerMetre * (away - kNearBy), kMostAging) * kTick;
    if (wing.life > 0) return false;
    return std::none_of(wing.ships.begin(), wing.ships.end(),
                        [this](const std::string& name) { return fleet_.id(name) == skirmish_.target(); });
}

}  // namespace fl
