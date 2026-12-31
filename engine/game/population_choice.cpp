#include "game/population_choice.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>

namespace fl {
namespace {

constexpr float kBeside = 2000, kAhead = 4000;  // metres to a zone the player is not in yet (content.dll 0x06f5b000)
constexpr float kAheadTan = 0.7f;               // of the 35 degrees to each side of the nose
constexpr float kBesideShare = 0.6f, kAheadShare = 0.33f;  // of the density, content.dll 0x06f5b690
constexpr float kLoop = 5000;                              // ends closer than this: content.dll 0x06f37110
constexpr float kPathStep = 200;                           // content.dll 0x06f64800, 0x06f61800
constexpr int kPathSteps = 15;
constexpr float kPi = 3.14159265f;

// ponytail: samples the cone in front of the ship at a few distances; the original asks its zone tree.
bool lies_ahead(const Zone& zone, const Viewer& viewer) {
    if (distance_to(zone, viewer.position) > kAhead) return false;
    for (const float away : {1000.0f, 2000.0f, 3000.0f, kAhead})
        if (distance_to(zone, viewer.position + viewer.forward * away) <= away * kAheadTan) return true;
    return false;
}

float size_of(const PopulationZone& zone) {
    return zone.lane ? 0 : zone.shape.radius();
}

// One of the weights, the size of the list if all are 0.
size_t draw(const std::vector<float>& weights, Dice& dice) {
    float all = 0;
    for (const float weight : weights) all += std::max(0.0f, weight);
    if (all <= 0) return weights.size();
    float left = dice.next() * all;
    size_t last = 0;
    for (size_t i = 0; i < weights.size(); ++i) {
        if (weights[i] <= 0) continue;
        last = i;
        left -= weights[i];
        if (left < 0) break;
    }
    return last;
}

// The numbers of the formations a permutation tries, in its order. ponytail: a star ("create this one as well") counts
// like the others; one file of the game has one.
std::vector<size_t> formations_of(const Encounter& encounter, Dice& dice) {
    std::vector<size_t> numbers;
    std::vector<float> weights;
    weights.reserve(encounter.permutations.size());
    for (const Permutation& permutation : encounter.permutations) weights.push_back(permutation.weight);
    const size_t drawn = draw(weights, dice);
    if (drawn == weights.size()) {  // no [Creation]: all of them
        for (size_t i = 0; i < encounter.formations.size(); ++i) numbers.push_back(i);
        return numbers;
    }
    const std::string& list = encounter.permutations[drawn].formations;
    for (size_t at = list.find_first_of("0123456789"); at != std::string::npos;) {
        const size_t end = list.find_first_not_of("0123456789", at);
        const size_t number = std::strtoul(list.substr(at, end - at).c_str(), nullptr, 10);
        if (number < encounter.formations.size()) numbers.push_back(number);
        at = end == std::string::npos ? end : list.find_first_of("0123456789", end);
    }
    return numbers;
}

// No warships, no repair ships and lifters: fighters, freighters and transports, those of smugglers too.
bool small_enough(const NpcShip& ship) {
    return std::any_of(ship.kinds.begin(), ship.kinds.end(), [](const std::string& kind) {
        for (const char* wanted : {"class_fighter", "class_freighter", "class_transport"})
            if (kind.rfind(wanted, 0) == 0) return true;
        return false;
    });
}

bool belongs(const NpcShip& ship, const std::set<std::string>& ship_class) {
    return std::any_of(ship.kinds.begin(), ship.kinds.end(),
                       [&](const std::string& kind) { return ship_class.count(kind) != 0; });
}

// Traders go from dock to dock, in any zone; beside a path the others wander.
bool has_a_way(const EncounterFormation& formation, const PopulationZone& zone) {
    if (formation.behavior == "trade") return true;
    return formation.behavior == (zone.path.empty() ? "wander" : "patrol_path");
}

// Fills a plan with ships of the factions.
class WingDraft {
public:
    WingDraft(const ShipRoster& roster, size_t room, Dice& dice) : roster_(roster), room_(room), dice_(dice) {}

    bool fill(WingPlan& plan, const Encounter& encounter, const ZoneEncounter& call) const {
        std::vector<float> weights;
        weights.reserve(call.factions.size());
        for (const auto& faction : call.factions) weights.push_back(faction.second);
        const size_t drawn = draw(weights, dice_);
        if (drawn == weights.size()) return false;
        const auto faction = roster_.factions.find(call.factions[drawn].first);
        if (faction == roster_.factions.end()) return false;
        for (const size_t number : formations_of(encounter, dice_)) {
            const EncounterFormation& formation = encounter.formations[number];
            if (!has_a_way(formation, *plan.zone)) continue;
            plan.ships = crew_of(formation, faction->second, call.difficulty);
            if (plan.ships.empty() || plan.ships.size() > room_) continue;
            plan.faction = faction->first;
            plan.trader = formation.behavior == "trade";
            const auto shape = faction->second.formations.find(formation.formation);
            plan.shape = shape == faction->second.formations.end() ? formation.formation : shape->second;
            return true;
        }
        return false;
    }

private:
    // All its wings or, if one of them finds no ship, nothing (content.dll 0x06ef54e0).
    std::vector<std::string> crew_of(const EncounterFormation& formation, const Faction& faction,
                                     int difficulty) const {
        std::vector<std::string> ships;
        for (const EncounterWing& wing : formation.wings)
            for (int left = dice_.between(wing.at_least, wing.at_most); left > 0; --left) {
                const std::string ship = draw_ship(faction, wing.ship_class, difficulty);
                if (ship.empty()) return {};
                ships.push_back(ship);
            }
        return ships;
    }

    // The difficulty is a ship class too (diffN has the member dN) and has to match exactly (content.dll 0x06f35890).
    std::string draw_ship(const Faction& faction, const std::string& ship_class, int difficulty) const {
        const auto wanted = roster_.classes.find(ship_class);
        if (wanted == roster_.classes.end()) return "";
        std::vector<const std::string*> fitting;
        for (const std::string& name : faction.ships) {
            const auto ship = roster_.ships.find(name);
            if (ship != roster_.ships.end() && ship->second.ranks.count(difficulty) && small_enough(ship->second) &&
                belongs(ship->second, wanted->second))
                fitting.push_back(&name);
        }
        if (fitting.empty()) return "";
        return *fitting[static_cast<size_t>(dice_.between(0, static_cast<int>(fitting.size()) - 1))];
    }

    const ShipRoster& roster_;
    size_t room_;
    Dice& dice_;
};

struct ZonesAround {
    std::vector<const PopulationZone*> inside, beside, ahead;
};

// Of the zones the player is in, every path and the smallest other one, at a random place in the order.
ZonesAround zones_around(const SystemPopulation& population, const Viewer& viewer, Dice& dice) {
    ZonesAround around;
    const PopulationZone* smallest = nullptr;
    for (const PopulationZone& zone : population.zones) {
        if (zone.encounters.empty() && !zone.closed) continue;
        const float away = distance_to(zone.shape, viewer.position);
        const bool may_wait_outside = zone.additive && !zone.closed;
        if (away <= 0 && !zone.path.empty())
            around.inside.push_back(&zone);
        else if (away <= 0)
            smallest = !smallest || size_of(zone) < size_of(*smallest) ? &zone : smallest;
        else if (may_wait_outside && away <= kBeside)
            around.beside.push_back(&zone);
        else if (may_wait_outside && lies_ahead(zone.shape, viewer))
            around.ahead.push_back(&zone);
    }
    if (smallest)
        around.inside.insert(around.inside.begin() + dice.between(0, static_cast<int>(around.inside.size())), smallest);
    return around;
}

}  // namespace

float distance_to(const Zone& zone, Vec3 point) {
    const float depth = zone.depth(point);
    if (depth < 1) return 0;
    const Vec3 p = unturn_direction(zone.turn, point - zone.position);
    const auto beyond = [](float along, float half) { return std::max(0.0f, std::abs(along) - half); };
    switch (zone.shape) {
        case Zone::Shape::Box:
            return length({beyond(p.x, zone.size.x / 2), beyond(p.y, zone.size.y / 2), beyond(p.z, zone.size.z / 2)});
        case Zone::Shape::Cylinder:
            return length({beyond(length({p.x, 0, p.z}), zone.size.x), beyond(p.y, zone.size.y / 2), 0});
        case Zone::Shape::Ring:  // the hole of a ring counts as inside: no ring brings ships
            return length({beyond(length({p.x, 0, p.z}), zone.size.x), beyond(p.y, zone.size.z / 2), 0});
        case Zone::Shape::Sphere:
        case Zone::Shape::Ellipsoid:
            break;
    }
    return length(p) - length(p) / depth;  // along the line to the middle
}

// content.dll 0x06f5b000 and 0x06f5b690
ZonesHere zones_here(const SystemPopulation& population, const Viewer& viewer, Dice& dice) {
    const ZonesAround around = zones_around(population, viewer, dice);
    if (std::any_of(around.inside.begin(), around.inside.end(),
                    [](const PopulationZone* zone) { return zone->density <= 0; }))
        return {};
    int most = 0;
    for (const PopulationZone* zone : around.inside) most = std::max(most, zone->density);
    for (const PopulationZone* zone : around.beside)
        if (static_cast<float>(zone->density) * kBesideShare > static_cast<float>(most)) most = zone->density;
    ZonesHere here;
    for (const PopulationZone* zone : around.inside) here.zones.push_back({zone, most});
    for (const PopulationZone* zone : around.beside) here.zones.push_back({zone, most});
    for (const PopulationZone* zone : around.ahead)
        here.zones.push_back({zone, static_cast<int>(static_cast<float>(zone->density) * kAheadShare), true});
    return here;
}

// content.dll 0x06ef9940
float repop_chance(int most, int ships, double repop_seconds) {
    const double seconds = repop_seconds <= 0 ? 1 : repop_seconds;
    return static_cast<float>(std::clamp((most - ships) / seconds, 0.0, 1.0));
}

std::optional<WingPlan> plan_wing(const SystemPopulation& population, const ShipRoster& roster,
                                  const WingRequest& request, Dice& dice) {
    const PopulationZone& zone = request.zone;
    const WingDraft draft(roster, request.room, dice);
    std::vector<float> weights;
    weights.reserve(zone.encounters.size());
    for (const ZoneEncounter& call : zone.encounters) weights.push_back(call.weight);
    WingPlan plan;
    plan.zone = &zone;
    // One that can bring nothing is taken out and the next one is drawn (content.dll 0x06ef95d0).
    for (size_t drawn = draw(weights, dice); drawn < weights.size(); drawn = draw(weights, dice)) {
        const ZoneEncounter& call = zone.encounters[drawn];
        const auto encounter = population.encounters.find(call.name);
        if (encounter != population.encounters.end() && draft.fill(plan, encounter->second, call)) return plan;
        weights[drawn] = 0;
    }
    return std::nullopt;
}

float PatrolPath::length() const {
    float all = 0;
    for (size_t i = 1; i < points.size(); ++i) all += fl::length(points[i] - points[i - 1]);
    return loop && points.size() > 1 ? all + fl::length(points.front() - points.back()) : all;
}

Vec3 PatrolPath::at(float along) const {
    if (points.empty()) return {};
    if (loop) {
        const float round = length();
        along = round > 0 ? along - std::floor(along / round) * round : 0;
    }
    if (along <= 0) return points.front();
    const size_t legs = loop ? points.size() : points.size() - 1;
    for (size_t i = 0; i < legs; ++i) {
        const Vec3 way = points[(i + 1) % points.size()] - points[i];
        const float leg = fl::length(way);
        if (leg > 0 && along <= leg) return points[i] + way * (along / leg);
        along -= leg;
    }
    return loop ? points.front() : points.back();
}

float PatrolPath::nearest(Vec3 point) const {
    float best = 0, away = std::numeric_limits<float>::max(), before = 0;
    const size_t legs = loop ? points.size() : points.size() - 1;
    for (size_t i = 0; i < legs && points.size() > 1; ++i) {
        const Vec3 way = points[(i + 1) % points.size()] - points[i];
        const float leg = fl::length(way);
        const float along = leg > 0 ? std::clamp(dot(point - points[i], way) / leg, 0.0f, leg) : 0;
        const float there = fl::length(point - at(before + along));
        if (there < away) {
            away = there;
            best = before + along;
        }
        before += leg;
    }
    return best;
}

std::vector<Vec3> PatrolPath::ahead(float along, Way way) const {
    const bool onward = way == Way::Onwards;
    const size_t count = points.size();
    size_t next = 0;  // the first point behind that place, on a loop the start again for the last leg
    for (float left = along; next + 1 < count + (loop ? 1 : 0); ++next) {
        const float leg = fl::length(points[(next + 1) % count] - points[next]);
        if (left < leg) break;
        left -= leg;
    }
    std::vector<Vec3> to_come;
    if (loop) {
        for (size_t i = 0; i < count; ++i)
            to_come.push_back(points[onward ? (next + 1 + i) % count : (next + count - i) % count]);
    } else if (onward) {
        for (size_t i = std::min(next + 1, count); i < count; ++i) to_come.push_back(points[i]);
    } else {
        for (size_t i = std::min(next + 1, count); i-- > 0;) to_come.push_back(points[i]);
    }
    return to_come;
}

// content.dll 0x06f37110, 0x06f76380: the ends of the cylinders, at a joint the middle between the two nearest ends.
PatrolPath patrol_path(const SystemPopulation& population, const std::string& label) {
    std::map<int, std::pair<Vec3, Vec3>> stretches;
    for (const PopulationZone& zone : population.zones) {
        if (zone.path.empty() || zone.path[0] != label) continue;
        const Vec3 half = transform_direction(zone.shape.turn, {0, zone.shape.size.y / 2, 0});
        for (size_t i = 1; i < zone.path.size(); ++i)
            stretches[std::atoi(zone.path[i].c_str())] = {zone.shape.position - half, zone.shape.position + half};
    }
    std::vector<std::pair<Vec3, Vec3>> legs;
    for (int number = 1; stretches.count(number); ++number) legs.push_back(stretches[number]);
    PatrolPath path;
    if (legs.empty()) return path;
    const auto gap = [](Vec3 end, const std::pair<Vec3, Vec3>& leg) {
        return std::min(length(leg.first - end), length(leg.second - end));
    };
    // Each stretch is turned so that it ends at the next one.
    for (size_t i = 0; i < legs.size(); ++i) {
        const bool turn = i + 1 < legs.size() ? gap(legs[i].first, legs[i + 1]) < gap(legs[i].second, legs[i + 1])
                                              : i > 0 && length(legs[i].second - legs[i - 1].second) <
                                                             length(legs[i].first - legs[i - 1].second);
        if (turn) std::swap(legs[i].first, legs[i].second);
    }
    path.points.push_back(legs.front().first);
    for (size_t i = 1; i < legs.size(); ++i) path.points.push_back((legs[i - 1].second + legs[i].first) * 0.5f);
    path.points.push_back(legs.back().second);
    path.loop = length(path.points.front() - path.points.back()) < kLoop;
    return path;
}

std::optional<float> place_on_path(const PatrolPath& path, Vec3 player, float least, Dice& dice) {
    if (path.points.size() < 2) return std::nullopt;
    const float middle = path.nearest(player), side = dice.next() < 0.5f ? -1.0f : 1.0f;
    const float whole = path.length();
    for (int step = 0; step <= kPathSteps; ++step)
        for (const float way : {side, -side}) {
            const float along = middle + way * static_cast<float>(step) * kPathStep;
            if (!path.loop && (along < 0 || along > whole)) continue;
            if (length(path.at(along) - player) >= least) return path.loop ? std::fmod(along + whole, whole) : along;
        }
    return std::nullopt;
}

Vec3 some_direction(Dice& dice) {
    constexpr float kSteep = 0.2f;  // assumed
    const float angle = dice.next() * 2 * kPi;
    return normalize({std::cos(angle), (dice.next() * 2 - 1) * kSteep, std::sin(angle)});
}

}  // namespace fl
