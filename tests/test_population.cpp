// The population of the systems: which encounters the zones call for and what the encounter files say they consist of.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/population.h"
#include "data/reputation.h"
#include "data/texts.h"
#include "data/universe.h"
#include "front_end_test.h"
#include "game/population.h"
#include "game/population_choice.h"
#include "game/sector.h"
#include "game/trader_route.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "story_test.h"

namespace {

using re::test::check;

constexpr bool kGerman = false;

fl::IniEntry line(const char* name, std::initializer_list<const char*> values) {
    fl::IniEntry entry{name, {}};
    for (const char* text : values) entry.values.push_back({fl::IniValue::Type::String, 0, 0, text});
    return entry;
}

// The names a zone uses that lead nowhere: encounters without a file, factions the game does not know.
std::string unknown_names(const fl::SystemPopulation& population, const fl::FactionBook& book) {
    std::set<std::string> unknown;
    for (const fl::PopulationZone& zone : population.zones)
        for (const fl::ZoneEncounter& encounter : zone.encounters) {
            const auto file = population.encounters.find(encounter.name);
            if (file == population.encounters.end() || file->second.formations.empty()) unknown.insert(encounter.name);
            for (const auto& faction : encounter.factions)
                if (!book.find(faction.first)) unknown.insert(faction.first);
        }
    std::string names;
    for (const std::string& name : unknown) names += " " + name;
    return names;
}

size_t zones_with_encounters(const fl::SystemPopulation& population) {
    size_t zones = 0;
    for (const fl::PopulationZone& zone : population.zones) zones += !zone.encounters.empty();
    return zones;
}

RE_TEST(population_factions_belong_to_the_encounter_before) {
    const fl::IniSection zone{"Zone",
                              {line("nickname", {"Zone_A"}), line("density", {"6"}), line("path_label", {"Navy", "1"}),
                               line("encounter", {"Area_Defend", "11", "0.25"}), line("faction", {"LI_N_GRP", "0.75"}),
                               line("faction", {"li_p_grp", "0.25"}), line("encounter", {"area_scout", "3", "0.5"}),
                               line("faction", {"fc_x_grp", "1"})}};
    const fl::SystemPopulation read = fl::read_population({{"SystemInfo", {}}, zone});
    check(read.zones.size() == 1, "one zone");
    const fl::PopulationZone& got = read.zones[0];
    check(got.nickname == "zone_a" && got.density == 6 && got.path == std::vector<std::string>{"Navy", "1"},
          "the values of the zone");
    check(got.encounters.size() == 2 && got.encounters[0].name == "area_defend" && got.encounters[0].difficulty == 11 &&
              got.encounters[0].weight == 0.25f,
          "the encounters in their order");
    check(got.encounters[0].factions.size() == 2 && got.encounters[0].factions[0].first == "li_n_grp" &&
              got.encounters[1].factions.size() == 1 && got.encounters[1].factions[0].first == "fc_x_grp",
          "each faction belongs to the encounter before it");

    fl::IniSection crowded{"Zone", {}};
    crowded.entries.assign(65, line("encounter", {"a", "1", "1"}));
    bool threw = false;
    try {
        fl::read_population({crowded});
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "a zone with 65 encounters is broken");
}

RE_TEST_DATA(data_population_of_new_york) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::SystemPopulation population = fl::load_population(install, "Li01");
    check(zones_with_encounters(population) > 0, "New York has zones with encounters");
    const std::string unknown = unknown_names(population, fl::load_factions(install));
    check(unknown.empty(), "every encounter has its file and every faction is known:" + unknown);
    std::printf("     Li01: %zu zones, %zu with encounters, %zu encounter files\n", population.zones.size(),
                zones_with_encounters(population), population.encounters.size());
}

RE_TEST_DATA(data_population_of_every_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FactionBook book = fl::load_factions(install);
    size_t systems = 0, zones = 0, crowded = 0, encounters = 0, files = 0;
    std::set<std::string> ship_classes;
    std::string unknown;
    size_t empty_permutations = 0;
    for (const fl::StarSystem& system : fl::list_systems(install)) {
        const fl::SystemPopulation population = fl::load_population(install, system.nickname);
        const std::string names = unknown_names(population, book);
        if (!names.empty()) unknown += " " + system.nickname + ":" + names;
        ++systems;
        zones += population.zones.size();
        crowded += zones_with_encounters(population);
        files += population.encounters.size();
        for (const fl::PopulationZone& zone : population.zones) encounters += zone.encounters.size();
        for (const auto& encounter : population.encounters) {
            for (const fl::Permutation& permutation : encounter.second.permutations)
                empty_permutations += permutation.formations.empty() || permutation.weight <= 0;
            for (const fl::EncounterFormation& formation : encounter.second.formations)
                for (const fl::EncounterWing& wing : formation.wings) ship_classes.insert(wing.ship_class);
        }
    }
    std::printf("     %zu systems, %zu zones, %zu with encounters, %zu encounters, %zu files named\n", systems, zones,
                crowded, encounters, files);
    std::printf("     ship classes:");
    for (const std::string& name : ship_classes) std::printf(" %s", name.c_str());
    std::printf("\n");
    check(unknown.empty(), "every encounter has its file and every faction is known:" + unknown);
    check(empty_permutations == 0, "every permutation has a list and a weight: " + std::to_string(empty_permutations));
    check(crowded > 0 && !ship_classes.empty(), "the systems have a population");
}

// Two factions, one with a fighter for every difficulty and one that can send nothing; a patrol of two to four.
struct MadeUp {
    fl::SystemPopulation population;
    fl::ShipRoster roster;

    MadeUp() {
        roster.classes = {{"sc_fighters", {"class_fighter"}}, {"sc_cruisers", {"class_cruiser"}}};
        for (const char* name : {"light", "heavy", "ace"})
            roster.ships[name] = {name, name, "pilot", {1, 2}, {"class_fighter", "d1", "d2"}};
        roster.ships["cruiser"] = {"cruiser", "cruiser", "pilot", {1}, {"class_cruiser", "d1"}};
        roster.factions["navy"].ships = {"light", "heavy", "ace", "cruiser"};
        roster.factions["navy"].formations = {{"fighters", "wedge"}};
        roster.factions["poor"].ships = {"cruiser"};
        fl::EncounterFormation patrol;
        patrol.wings = {{"sc_fighters", 1, 1, ""}, {"sc_fighters", 1, 3, ""}};
        patrol.formation = "fighters";
        patrol.behavior = "wander";
        population.encounters["patrol"] = {{patrol}, {{"0", 1, 0}}};
        fl::EncounterFormation fleet = patrol;
        fleet.wings = {{"sc_cruisers", 1, 1, ""}};
        population.encounters["fleet"] = {{fleet}, {{"0", 1, 0}}};
        population.zones.push_back(zone("home", 7000, 6));
        population.zones[0].encounters = {{"patrol", 1, 1, {{"navy", 1.0f}}}, {"fleet", 1, 5, {{"navy", 1.0f}}}};
    }

    static fl::PopulationZone zone(const char* name, float radius, int density) {
        fl::PopulationZone zone;
        zone.nickname = name;
        zone.shape.size = {radius, radius, radius};
        zone.density = density;
        zone.repop_seconds = 10;
        zone.encounters = {{"patrol", 1, 1, {{"navy", 1.0f}}}};
        return zone;
    }

    std::string wings(std::uint32_t seed, size_t room = 16) const {
        fl::Dice dice(seed);
        std::string all;
        for (int i = 0; i < 20; ++i) {
            const std::optional<fl::WingPlan> plan =
                fl::plan_wing(population, roster, {population.zones[0], room}, dice);
            if (!plan) continue;
            all += plan->faction + "/" + plan->shape + ":";
            for (const std::string& ship : plan->ships) all += ship + ",";
        }
        return all;
    }
};

RE_TEST(population_same_seed_same_ships) {
    const MadeUp made;
    const std::string wings = made.wings(7);
    check(!wings.empty() && wings == made.wings(7), "the same seed brings the same wings");
    check(wings != made.wings(8), "another seed brings others");
    check(wings.find("navy/wedge:") != std::string::npos, "in the shape of the faction: " + wings);
    check(wings.find("cruiser") == std::string::npos, "no big ships, whatever their weight");
}

RE_TEST(population_respects_the_cap) {
    MadeUp made;
    fl::Dice dice(3);
    for (int i = 0; i < 200; ++i) {
        const std::optional<fl::WingPlan> plan =
            fl::plan_wing(made.population, made.roster, {made.population.zones[0], 3}, dice);
        check(!plan || (plan->ships.size() >= 2 && plan->ships.size() <= 3), "two or three ships fit into the room");
    }
    check(made.wings(3, 1).empty(), "a wing that does not fit does not come");
    made.population.zones[0].encounters[0].factions = {{"poor", 1.0f}};
    check(made.wings(3).empty(), "nor one whose faction has no such ship");
    check(fl::repop_chance(6, 6, 10) == 0 && fl::repop_chance(6, 8, 10) == 0, "enough ships: no more");
    check(std::abs(fl::repop_chance(6, 5, 20) - 0.05f) < 1e-6f, "one missing, 20 s: 5 % a beat");
}

RE_TEST(population_zones_that_overlap) {
    MadeUp made;
    made.population.zones.push_back(MadeUp::zone("inner", 1000, 3));
    fl::PopulationZone path = MadeUp::zone("path", 750, 4);
    path.path = {"patrol", "1"};
    made.population.zones.push_back(path);
    const auto names = [&](fl::Vec3 at) {
        fl::Dice dice(1);
        std::set<std::string> found;
        for (const auto& entry : fl::zones_here(made.population, {at, {}, {0, 0, 1}}, dice).zones)
            found.insert(entry.zone->nickname + "/" + std::to_string(entry.most));
        return found;
    };
    check(names({0, 0, 0}) == std::set<std::string>{"inner/4", "path/4"}, "the smallest one and every path");
    check(names({5000, 0, 0}) == std::set<std::string>{"home/6"}, "only the outer one, the others are too far away");
    check(names({8000, 0, 0}) == std::set<std::string>{"home/6"}, "one the player is close to");
    check(names({30000, 0, 0}).empty(), "nothing far outside");
    made.population.zones[1].density = 0;
    made.population.zones[1].closed = true;
    check(names({0, 0, 0}).empty(), "one with density = 0 keeps everybody away");
}

RE_TEST(population_a_path_joins_its_stretches) {
    // Two cylinders of 10 km along x, the second one written the other way round, 100 m between them.
    fl::SystemPopulation population;
    for (int i = 0; i < 2; ++i) {
        fl::PopulationZone zone = MadeUp::zone("path", 750, 3);
        zone.shape.shape = fl::Zone::Shape::Cylinder;
        zone.shape.size = {750, 10000, 0};
        zone.shape.turn = fl::rotation_z(i ? 1.5707963f : -1.5707963f);
        zone.shape.position = {i ? 15100.0f : 5000.0f, 0, 0};
        zone.path = {"way", std::to_string(i + 1)};
        population.zones.push_back(zone);
    }
    const fl::PatrolPath path = fl::patrol_path(population, "way");
    check(path.points.size() == 3 && !path.loop && std::abs(path.length() - 20100) < 1, "three points, 20.1 km");
    if (path.points.size() != 3) return;
    check(std::abs(path.points[0].x) < 1 && std::abs(path.points[1].x - 10050) < 1 &&
              std::abs(path.points[2].x - 20100) < 1,
          "from the free end over the middle of the joint to the other one");
    check(std::abs(path.nearest({12000, 300, 0}) - 12000) < 1, "the place beside the player");
    check(path.ahead(12000, fl::Way::Onwards).size() == 1 && path.ahead(12000, fl::Way::Back).size() == 2,
          "the way on and the way back");
    fl::Dice dice(5);
    const std::optional<float> place = fl::place_on_path(path, {12000, 0, 0}, 2500, dice);
    check(place && std::abs(std::abs(*place - 12000) - 2600) < 1, "the first step of 200 m that is far enough");
    check(!fl::place_on_path(path, {10000, 0, 0}, 5000, dice), "none within 3 km");
}

// Bases A and B with a lane from one to the other, a near one and one behind a planet.
struct Traders {
    fl::Sector sector;

    Traders() {
        base("a", {0, 0, 0});
        base("near", {0, 0, -3000});
        base("b", {50000, 0, 0});
        base("hidden", {0, 0, 20000});
        add("ring_1", "TRADELANE_RING", {2000, 0, 0}, 100).object.next_ring = "ring_2";
        add("ring_2", "TRADELANE_RING", {48000, 0, 0}, 100).object.prev_ring = "ring_1";
        add("planet", "PLANET", {0, 0, 10000}, 4000);
    }

    fl::Thing& add(const char* name, const char* type, fl::Vec3 at, float radius) {
        fl::Thing thing;
        thing.object.nickname = name;
        thing.object.position = at;
        thing.type = type;
        thing.radius = radius;
        thing.outward = {0, 1, 0};
        sector.things.push_back(thing);
        return sector.things.back();
    }

    void base(const char* name, fl::Vec3 at) {
        fl::Thing& thing = add(name, "STATION", at, 100);
        thing.dockable = true;
        thing.object.dock_with = name;
    }

    // "ring_1>ring_2,b" for the orders from the dock at A to a thing.
    std::string orders_to(const char* goal) const {
        std::string all;
        for (const fl::MissionOrder& order : fl::trade_orders(sector, {0, 500, 0}, sector.find(goal)))
            all += (all.empty() ? "" : ",") + order.target + (order.names.empty() ? "" : ">" + order.names[0]);
        return all;
    }
};

RE_TEST(population_traders_go_from_dock_to_dock) {
    const Traders traders;
    check(traders.orders_to("b") == "ring_1>ring_2,b", "far: through the lane, " + traders.orders_to("b"));
    check(traders.orders_to("near") == "near", "a short hop goes straight");
    fl::Dice dice(1);
    std::set<std::string> goals;
    for (int i = 0; i < 100; ++i) {
        // only A lies in reach of the player
        const std::optional<fl::TradeRun> run = fl::choose_trade(traders.sector, {{0, 2000, 0}, 100, 1600, 200}, dice);
        check(run && fl::length(run->start - fl::Vec3{0, 500, 0}) < 1, "it comes out of the dock at A");
        if (run) goals.insert(traders.sector.things[static_cast<size_t>(run->goal)].object.nickname);
    }
    check(goals == std::set<std::string>{"near", "b"}, "never through the planet");
    check(!fl::choose_trade(traders.sector, {{0, 90000, 0}, 100, 4000, 200}, dice), "no dock here, no trader");
}

// The ships the battle has beside the player's, by their id.
std::map<int, fl::Vec3> others(fl::Voyage& voyage) {
    std::map<int, fl::Vec3> ships;
    const fl::Battle* battle = voyage.skirmish().fight();
    if (!battle) return ships;
    for (const auto& entry : battle->fighters())
        if (entry.first != voyage.skirmish().player()) ships[entry.first] = entry.second.ship.position;
    return ships;
}

void fly(fl::Voyage& voyage, double seconds) {
    const int steps = static_cast<int>(std::lround(seconds * 10));
    for (int i = 0; i < steps; ++i) voyage.advance(0.1);
}

// A voyage with traffic that has just been launched from Manhattan and stands there with its engines off.
struct Flight {
    fl::Install install;
    fl::Texts texts;
    fl::Voyage voyage;

    explicit Flight(const std::string& game_dir)
        : install(fl::open_install(game_dir)), texts(fl::load_texts(install)), voyage(install, texts, kGerman) {
        voyage.launch("Li01_01_Base");
        voyage.populate(true);
    }
};

RE_TEST_DATA(data_population_patrols_new_york) {
    Flight flight(game_dir);
    std::map<int, fl::Vec3> first;
    std::set<int> seen;
    size_t most = 0;
    float farthest = 0;
    for (int second = 0; second < 120; ++second) {
        fly(flight.voyage, 1);
        if (second == 10) flight.voyage.space().hold();
        const std::map<int, fl::Vec3> now = others(flight.voyage);
        most = std::max(most, now.size());
        for (const auto& ship : now) {
            seen.insert(ship.first);
            farthest = std::max(farthest, fl::length(ship.second - first.emplace(ship).first->second));
        }
    }
    const std::map<int, fl::Vec3> now = others(flight.voyage);
    std::printf("     %zu ships after 120 s, %zu at most, %zu in all, one flew %.0f m from where it came\n", now.size(),
                most, seen.size(), farthest);
    check(!now.empty(), "somebody is there");
    check(most <= fl::kMostTraffic, "never more than the cap");
    check(farthest > 1000, "and flies its way");
    for (const auto& ship : now)
        check(!flight.voyage.skirmish().battle().hostile(ship.first, flight.voyage.skirmish().player()), "no enemy");
    fltest::picture_of(flight.voyage, "traffic");

    Flight again(game_dir);
    for (int second = 0; second < 120; ++second) {
        fly(again.voyage, 1);
        if (second == 10) again.voyage.space().hold();
    }
    bool same = others(again.voyage).size() == now.size();
    for (const auto& ship : others(again.voyage)) same = same && now.count(ship.first);
    check(same, "the same flight meets the same ships");
}

// Whether a dock of the sector is this close.
bool at_a_base(const fl::Sector& sector, fl::Vec3 at) {
    return std::any_of(sector.things.begin(), sector.things.end(), [&](const fl::Thing& thing) {
        return thing.dockable && !thing.object.dock_with.empty() &&
               fl::length(thing.object.position - at) < thing.radius + 1000;
    });
}

// Whether one of these ships has lost some of its hull.
bool somebody_hurt(fl::Voyage& voyage, const std::set<int>& ships) {
    return std::any_of(ships.begin(), ships.end(), [&](int id) {
        const fl::Fighter* ship = voyage.skirmish().battle().find(id);
        return ship && ship->hull < ship->spec.hull;
    });
}

// Looks back at the first of them from up the lane (FREELANCER_PICTURES).
void look_at_rider(fl::Voyage& voyage) {
    const std::map<int, fl::LaneRide> riders = voyage.traffic()->riders();
    if (riders.empty()) return;
    const auto rider = riders.begin();
    const fl::Vec3 at = others(voyage).at(rider->first);
    const fl::Sector& sector = voyage.space().sector();
    const fl::Vec3 way = fl::normalize(sector.things[static_cast<size_t>(rider->second.ring)].object.position - at);
    fl::ShipState ship = voyage.space().ship();
    ship.position = at + way * 700 + fl::Vec3{0, 40, 0};
    ship.velocity = {};
    ship.rotation = fl::heading(at - ship.position);
    voyage.space().put(ship);
    fly(voyage, 0.1);
    fltest::picture_of(voyage, "trader-in-lane");
}

// The player's ship, at rest, beside this place.
void stand_beside(fl::Voyage& voyage, fl::Vec3 at) {
    fl::ShipState ship = voyage.space().ship();
    ship.position = at + fl::Vec3{0, 1000, 0};
    ship.velocity = {};
    ship.throttle = 0;
    voyage.space().put(ship);
}

RE_TEST_DATA(data_population_traders_ride_a_lane_and_dock) {
    Flight flight(game_dir);
    fl::Voyage& voyage = flight.voyage;
    // Where the lane from Manhattan starts: traders of the docks around it take it, and nobody near is taken away.
    const int ring = voyage.space().sector().find("Li01_Trade_Lane_Ring_147");
    check(ring >= 0, "the lane of New York");
    if (ring < 0) return;
    fly(voyage, 10);
    voyage.space().hold();
    stand_beside(voyage, voyage.space().sector().things[static_cast<size_t>(ring)].object.position);
    std::set<int> traders;
    bool hurt = false;
    int second = 0;
    for (; second < 600 && traders.empty(); ++second) {
        fly(voyage, 1);
        for (const auto& rider : voyage.traffic()->riders()) traders.insert(rider.first);
        hurt = hurt || somebody_hurt(voyage, traders);
    }
    check(!traders.empty(), "a trader rides a lane");
    if (traders.empty()) return;
    const size_t wing = traders.size();
    std::printf("     %zu ships in a lane after %d s\n", wing, second);
    look_at_rider(voyage);
    // The player stays beside them, or they are taken away as nobody is near.
    std::map<int, fl::Vec3> last = others(voyage);
    for (int step = 0; step < 6000 && !traders.empty(); ++step) {
        fly(voyage, 0.1);
        for (const auto& rider : voyage.traffic()->riders()) traders.insert(rider.first);
        hurt = hurt || somebody_hurt(voyage, traders);
        const std::map<int, fl::Vec3> now = others(voyage);
        for (auto it = traders.begin(); it != traders.end();) {
            const auto there = now.find(*it);
            if (there != now.end()) {
                last[*it] = there->second;
                ++it;
                continue;
            }
            check(at_a_base(voyage.space().sector(), last[*it]), "it went into a base");
            it = traders.erase(it);
        }
        if (traders.empty()) break;
        stand_beside(voyage, now.at(*traders.begin()));
    }
    check(traders.empty(), "all of them docked");
    check(!hurt, "and nobody shot at them");
}

RE_TEST_DATA(data_population_leaves_when_the_player_does) {
    Flight flight(game_dir);
    fl::Voyage& voyage = flight.voyage;
    const auto still_there = [&voyage](const std::map<int, fl::Vec3>& before) {
        const std::map<int, fl::Vec3> now = others(voyage);
        return std::any_of(now.begin(), now.end(), [&](const auto& ship) { return before.count(ship.first) != 0; });
    };
    fly(voyage, 10);
    std::map<int, fl::Vec3> before = others(voyage);
    check(!before.empty(), "ships around Manhattan");
    fl::ShipState ship = voyage.space().ship();
    ship.position = ship.position + fl::Vec3{0, 60000, 0};
    voyage.space().put(ship);
    fly(voyage, 8);
    check(others(voyage).empty(), "nobody is left when the player is far away");

    voyage.launch("Li01_01_Base");
    fly(voyage, 10);
    before = others(voyage);
    check(!before.empty(), "a launch brings new ones");
    voyage.space().enter("Li02");
    fly(voyage, 0.2);
    check(!still_there(before), "a jump leaves them behind");

    voyage.launch("Li01_01_Base");
    fly(voyage, 10);
    check(!others(voyage).empty(), "a launch brings new ones again");
    voyage.land("Li01_01_Base");
    check(others(voyage).empty(), "a landing takes them away");
}

RE_TEST_DATA(data_population_keeps_out_of_missions_and_jobs) {
    Flight flight(game_dir);
    fl::Voyage& voyage = flight.voyage;
    fly(voyage, 10);
    check(!others(voyage).empty(), "ships around Manhattan");
    voyage.begin_mission("M01a", nullptr);
    fl::Voyage alone(flight.install, flight.texts, kGerman);
    alone.begin_mission("M01a", nullptr);
    bool same = true;
    for (int second = 0; second < 40; ++second) {
        fly(voyage, 1);
        fly(alone, 1);
        same = same && others(voyage).size() == others(alone).size();
    }
    check(same, "40 s of the mission with its own ships only");

    Flight worker(game_dir);
    fl::PlayerState player = worker.voyage.player();
    player.done = {"M13"};
    worker.voyage.set_player(player);
    worker.voyage.land("Li01_01_Base");
    worker.voyage.enter_room("Bar");
    check(worker.voyage.accept_job(), "a job of the board");
    worker.voyage.press(re::kVkReturn);
    worker.voyage.release(re::kVkReturn);
    fly(worker.voyage, 0.1);
    if (!worker.voyage.docked().empty()) worker.voyage.fly_to(worker.voyage.docked());
    fly(worker.voyage, 20);
    check(worker.voyage.docked().empty() && worker.voyage.job(), "on the way to it");
    check(others(worker.voyage).empty(), "nobody else on the way");
    worker.voyage.abort_job();
    fly(worker.voyage, 60);
    check(!others(worker.voyage).empty(), "they come back after it");
}

RE_TEST_DATA(data_population_is_off_by_default) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    fly(voyage, 60);
    check(others(voyage).empty(), "nobody comes unasked");
    const auto flight_with = [&](bool traffic) {
        re::IniFile ini = fl::new_ini();
        fl::Mixer mixer;
        const auto front = fltest::front_end(game_dir, ini, mixer);
        if (traffic) front->allow_traffic(true);
        front->fly({"Li01_01_Base", "", 1, "", ""});
        fly(*front->voyage(), 10);
        return others(*front->voyage()).size();
    };
    check(flight_with(false) == 0, "nor from the menu");
    check(flight_with(true) > 0, "but when the program allows it");
}

}  // namespace
