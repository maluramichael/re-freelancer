// The story pilot's plans for M11 to M13.

#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/save.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/mission.h"
#include "game/voyage.h"
#include "re/vk.h"
#include "siege_m12.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using fltest::enemies_around;
using fltest::Siege;
using fltest::waiting_triggers;

// The plans of the three missions. Each one reads what a player sees (the objective, the room, the ships) and gives
// the orders a player gives.
std::string wanted_room(const Autopilot& pilot) {
    const std::string& name = pilot.story().name();
    const std::string& base = pilot.voyage.docked();
    if (name == "M12") {
        if (fl::same_name(base, "St02_01_base") && fl::same_name(pilot.voyage.visit()->room(), "deck")) return "";
        return "Bar";
    }
    const std::string& room = pilot.voyage.visit()->room();
    if (name == "M11") {  // the offer is made in a room that no door leads to; once it is taken one stands on the deck
        if (fl::same_name(base, "Li04_06_base"))
            return fl::same_name(room, "Deck2") || waiting_triggers(pilot.story()).count("bse_Osiris") ? "~" : "";
        return "";
    }
    if (name == "M13" && fl::same_name(base, "st01_01_base")) {
        if (pilot.story().objective().empty()) return "~";  // wait for the story, later (a lost ship) take off
        return fl::same_name(room, "Equipment") ? "Planetscape" : "";
    }
    // On the Osiris the story goes on in space: talk to who is there, then take off ("" is the launch button).
    if (name == "M13" && fl::same_name(base, "st01_02_base")) return "";
    if (name == "M13") return fl::same_name(room, "Bar") ? "Cityscape" : "Bar";  // the story ends on leaving the bar
    return "Bar";
}

bool talks(const Autopilot&) {
    return true;
}

// M13 asks for the great ship of the nomads ("Cap1") and for the generators of the sphere: the fighters around them
// grow back, shooting those leads nowhere. Of the generators of the lair (M12) the one with the fewest nomads around
// comes first, then the nearest.
const fl::Fighter* capital(const Autopilot& pilot) {
    const std::string objective = pilot.story().objective();
    std::string prefix;
    if (objective == "mlog_destroy_the_shield") prefix = "shield_generator";
    if (objective == "Cap1") prefix = "nomadcap";
    if (objective == "destroy_generators") prefix = "dyson_generator";
    if (objective == "destroy_generators_again") prefix = "final_generator";
    if (prefix.empty()) return nullptr;
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const fl::Fighter* best = nullptr;
    float least = 0;
    for (const std::string& name : pilot.story().fleet().names()) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        if (name.rfind(prefix, 0) != 0 || !ship->alive) continue;
        float cost = fl::length(ship->ship.position - at);
        // one enemy outweighs any distance between two of them
        if (prefix == "shield_generator")
            cost += 10000.0f * static_cast<float>(enemies_around(pilot, ship->ship.position));
        // but one already shot at is finished first: coming back for the rest costs most of a minute
        if (prefix == "shield_generator" && ship->hull < ship->spec.hull * 0.6f) cost -= 1000000.0f;
        if (!best || cost < least) {
            best = ship;
            least = cost;
        }
    }
    return best;
}

constexpr float kGunRange = 1200;

// The one to destroy is still out of reach of the guns.
bool on_the_way_to_the_capital(const Autopilot& pilot) {
    const fl::Fighter* ship = capital(pilot);
    return ship && fl::length(ship->ship.position - pilot.voyage.space().ship().position) > kGunRange;
}

// A ship that no longer moves, with an enemy near or far from where it wants to go, has run into the walls of the lair
// (M12) or into the sphere (M13): it has to back away and come in again. A player sees that, the autopilots do not.
struct Unstick {
    fl::Vec3 last{};
    double seen = 0, until = 0;

    bool operator()(const Autopilot& pilot) {
        const fl::Vec3 at = pilot.voyage.space().ship().position;
        if (pilot.time < until) return true;
        if (pilot.time - seen < 8) return false;
        fl::Vec3 place;
        const bool on_the_way =
            on_the_way_to_the_capital(pilot) || (pilot.objective_place(place) && fl::length(place - at) > 700);
        const bool stuck = fl::length(at - last) < 30 && (on_the_way || pilot.nearest_enemy() < fltest::kDanger);
        last = at;
        seen = pilot.time;
        if (stuck) until = pilot.time + 8;
        return stuck;
    }
};

// To another side of the enemy (or of the ship itself) each time, so that the next run comes in along another line.
void back_away(Autopilot& pilot) {
    const fl::Battle& battle = pilot.voyage.skirmish().battle();
    const fl::Fighter* enemy = battle.find(battle.nearest_enemy(pilot.voyage.skirmish().player()));
    constexpr fl::Vec3 kSides[] = {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, -1, 0}, {0, 0, -1}};
    const fl::Vec3 side = kSides[static_cast<int>(pilot.time / 30) % 6];
    const bool nearby = enemy && pilot.nearest_enemy() < fltest::kDanger;
    pilot.fly_to_point((nearby ? enemy->ship.position : pilot.voyage.space().ship().position) + side * 900, 100);
}

// The ships of the Walkers lead to the gate of Li01 and then through the escape of Li05: the wing flies with them.
bool stays_with_walker(const std::string& objective) {
    return objective == "mlog_13" || objective == "mlog_20" || objective == "mlog_16";
}

// The last stand in Li05 (M11) lasts two minutes whatever the player does, and the nomads who come for the player are
// replaced without end: one draws back from them to recharge instead of fighting on.
bool holds_out(const Autopilot& pilot) {
    return pilot.story().name() == "M11" && pilot.story().objective() == "mlog_16";
}

// The generators of the lair (M12) can only be hurt once King has said so, half a minute after the nomads have come.
// Until then the ship stays out of their reach: whoever fights them there has used up the batteries before it begins.
bool too_early(const Autopilot& pilot) {
    return pilot.story().name() == "M12" && pilot.story().objective().empty() &&
           fl::same_name(pilot.voyage.space().sector().system, "St02");
}

bool at_the_end(const Autopilot& pilot) {
    return pilot.story().name() == "M12" && fl::same_name(pilot.voyage.space().sector().system, "St01");
}

// The lair collapses behind the ship (M12): no time to fight any more, the countdown runs. Back in St01 the way to the
// Toledo wins the mission, the fight there does not have to be won.
bool escaping(const Autopilot& pilot) {
    const std::string objective = pilot.story().objective();
    // The way out of Li05 (M11): whoever stops for the nomads uses up the kits on them and dies there.
    if (pilot.story().name() == "M11" && objective == "mlog_21") return true;
    return pilot.story().name() == "M12" &&
           (objective == "mlog_engage_surrounding_nomads" || objective == "mlog_jump_back_to_st01" ||
            objective == "mlog_dock_with_jumphole" || at_the_end(pilot));
}

// The shield is down (M12): on to the airlock. A nomad in reach would turn the ship round on its last metres, and the
// fight there ends against the walls of the lair.
bool to_the_airlock(const Autopilot& pilot) {
    const std::string objective = pilot.story().objective();
    return objective == "mlog_above_the_airlock" || objective == "mlog_goto_the_airlock";
}

// The straight line from one side of the lair (M12) to the other runs into its walls: first outwards and up, then over
// the top until the ship is above the place. Returns false when it is.
bool over_the_lair(Autopilot& pilot, const fl::Vec3& place, float nearby) {
    constexpr fl::Vec3 kMiddle{-1377, 0, -1234};
    constexpr float kRoof = 400;
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    if (std::hypot(at.x - place.x, at.z - place.z) < nearby) return false;
    const fl::Vec3 aside{at.x - kMiddle.x, 0, at.z - kMiddle.z};
    const fl::Vec3 up = fl::length(aside) > 1 ? kMiddle + fl::normalize(aside) * 1900 : at;
    const fl::Vec3 above{place.x, kRoof + 200, place.z};
    // aimed past the place, or it is too near for the cruise engine
    const fl::Vec3 past = above + fl::normalize(above - at) * 3000;
    pilot.fly_to_point(at.y < kRoof ? fl::Vec3{up.x, kRoof + 200, up.z} : past, 100);
    return true;
}

// From the last shield generator over the lair to the airlock; from the lower airlock to the jump hole first straight
// on down, far enough that the cruise engine starts at once. Returns false when the ship is past the way.
bool round_the_lair(Autopilot& pilot) {
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    if (escaping(pilot)) {
        if (at.y < -900 || fl::length(at - fl::Vec3{-1373, -158, -1237}) > 1200) return false;
        pilot.fly_to_point({-1373, -5000, -1237}, 100);
        return true;
    }
    return pilot.story().objective() == "mlog_above_the_airlock" && over_the_lair(pilot, {-1377, 0, -1234}, 300);
}

// The great ship of the nomads has a hollow on its underside that no turret reaches (docs/loesungsweg.md).
fl::Vec3 hollow_of(const fl::Fighter& ship) {
    return ship.ship.position + fl::transform_direction(ship.ship.rotation, {20, -80, -20});
}

// Into the hollow on the cruise engine, aimed past it. fly_to_point leaves it 900 m before a place, and the slow way
// from there under the fire of all turrets cost up to 29 batteries and 29 repair kits (FRL-6732).
void fire_from_the_hollow(Autopilot& pilot, const fl::Fighter& ship) {
    constexpr float kBrake = 200;
    const fl::Vec3 hollow = hollow_of(ship), at = pilot.voyage.space().ship().position;
    if (fl::length(hollow - at) < kBrake) return pilot.fire_from(hollow, ship);
    pilot.fly_to_point(hollow + fl::normalize(hollow - at) * 4000, 100);
}

// When the first one is gone a second appears, which the guides leave alone: away from it (M13).
const fl::Fighter* second_ship(const Autopilot& pilot) {
    if (pilot.story().name() != "M13" || capital(pilot)) return nullptr;
    const fl::Fighter* ship = pilot.story().fleet().fighter("NomadCap2");
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    return ship && ship->alive && fl::length(ship->ship.position - at) < 2500 ? ship : nullptr;
}

// At it with the guns open, weaving from side to side so as not to stand still. Half a second to each side moves the
// ship by a few metres only: against the guards of the lair (M12) it takes longer, which has room for that.
void attack(Autopilot& pilot, const fl::Fighter& ship) {
    pilot.fly_to_point(ship.ship.position, 200.0f);  // within that the steering rests and the nose stays off
    const double side = pilot.story().name() == "M12" ? 4 : 0.5;
    const bool left = static_cast<int>(pilot.time / side) % 2 == 0;
    pilot.voyage.release(left ? 'D' : 'A');
    pilot.voyage.press(left ? 'A' : 'D');
    if (fl::length(ship.ship.position - pilot.voyage.space().ship().position) < kGunRange)
        pilot.voyage.press(re::kVkRButton);
}

// Under fire (M12, the hole out of St02 among sixteen nomads and the ring of Toledo behind it) the order to dock is
// deadly from afar: it slows down to 80 m/s 900 m before the place. So the ship goes in on the cruise engine, aimed
// past it, and gives the order when it is there. Returns false when it is.
bool rush(Autopilot& pilot, const std::string& place, float nearby) {
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int thing = sector.find(place);
    if (thing < 0) return false;
    const fl::Vec3 at = pilot.voyage.space().ship().position, there = sector.things[thing].object.position;
    if (fl::length(there - at) < nearby) return false;
    pilot.fly_to_point(there + fl::normalize(there - at) * 4000, 100);
    return true;
}

bool through_the_nomads(Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    if (objective != "mlog_jump_back_to_st01" && objective != "mlog_dock_with_jumphole") return false;
    return rush(pilot, "St02_to_St01_hole", 100);
}

// Objectives whose place no marker shows. Returns false for the others.
bool to_a_ship_or_the_sphere(Autopilot& pilot) {
    if (const fl::Fighter* walker =
            stays_with_walker(pilot.story().objective()) ? pilot.story().fleet().fighter("walker1") : nullptr) {
        pilot.fly_to_point(walker->ship.position, 1200);  // the ships of the Walkers lead to the gate: stay with them
        return true;
    }
    if (const fl::Fighter* orillion = pilot.story().objective() == "meet_orillion"
                                          ? pilot.story().fleet().fighter("Orillion")
                                          : nullptr) {  // no marker: the ship to meet is the marked one
        pilot.fly_to_point(orillion->ship.position, 200);
        return true;
    }
    if (pilot.story().objective() == "head_to_sphere") {  // no marker: the sphere is the middle of the system
        pilot.fly_to_point({}, 6000);
        return true;
    }
    // no marker: the last of the ships around the satellite may be far off, and the mission waits for every one (M11)
    for (int i = 1; pilot.story().objective() == "mlog_10" && i <= 6; ++i) {
        const fl::Fighter* ship = pilot.story().fleet().fighter("comsatangel" + std::to_string(i));
        if (!ship || !ship->alive) continue;
        pilot.fly_to_point(ship->ship.position, 200);
        return true;
    }
    return false;
}

// To the place the objective shows; a hole, a gate or a base takes the order to dock.
void to_the_objective(Autopilot& pilot) {
    const fl::MissionObjective* objective = pilot.story().objective_data();
    const fl::Sector& sector = pilot.voyage.space().sector();
    const int thing = objective && objective->kind == "rep_inst" ? sector.find(objective->target) : -1;
    const fl::Permits& permits = pilot.voyage.space().permits();
    if (thing >= 0 && sector.things[thing].dockable && permits.dock_maneuver &&
        permits.may_dock(sector.things[thing].object.nickname)) {  // a hole, a gate or a base: the ship docks
        pilot.order_to(objective->target, re::kVkF3);
        return;
    }
    fl::Vec3 place;
    if (thing < 0 && objective && fl::same_name(objective->target, "satellite") && pilot.objective_place(place)) {
        pilot.fly_to_point(place, 6000);  // let the wing come: stay out of the guns
    } else if (thing >= 0 || pilot.objective_place(place)) {
        if (thing >= 0) place = sector.things[thing].object.position;
        // M12 wants the player right on its marks: the lair, and the middle of the hole that leads out of it.
        pilot.fly_to_point(place, pilot.story().name() == "M12" ? 30.0f : 600.0f);
    }
}

// Nothing to be shot at: on along the way of the mission.
void travel(Autopilot& pilot) {
    if (too_early(pilot)) return pilot.fly_to_point({-5920, 9595, 4138}, 100);  // back to where the flight began
    if (pilot.flees(pilot) && !escaping(pilot) && !to_the_airlock(pilot)) return back_away(pilot);
    if (pilot.voyage.space().current_order() == fl::Order::Dock) return pilot.hands_off();  // the game docks us
    if (at_the_end(pilot)) {
        if (!rush(pilot, "St01_dock_ring_1", 700)) pilot.order_to("St01_dock_ring_1", re::kVkF3);
        return;
    }
    if (round_the_lair(pilot) || through_the_nomads(pilot)) return;
    if (pilot.story().objective() == "mlog_tractor_in_the_powercell") {  // out of the reactor with the tractor beam
        pilot.voyage.press('B');
        pilot.voyage.release('B');
        return;
    }
    // The order to dock at the airlock (M12) comes once, when the ship first passes it: in the fight for the shield,
    // and the fight takes the ship back. So the player presses the key.
    if (pilot.story().objective() == "mlog_goto_the_airlock" &&
        fl::length(pilot.voyage.space().ship().position - fl::Vec3{-1373, 100, -1237}) < 400) {
        pilot.order_to("St02_lair_enter", re::kVkF3);
        return;
    }
    if (!to_a_ship_or_the_sphere(pilot)) to_the_objective(pilot);
}

void fly(Autopilot& pilot, bool stuck, Siege& siege) {
    for (const int held :
         {static_cast<int>(re::kVkRButton), static_cast<int>('A'), static_cast<int>('D'), static_cast<int>('S')})
        pilot.voyage.release(held);
    const bool docks = pilot.voyage.space().current_order() == fl::Order::Dock;
    if (stuck && (on_the_way_to_the_capital(pilot) || (to_the_airlock(pilot) && !docks))) return back_away(pilot);
    if (holds_out(pilot)) {
        if (pilot.draws_back({40, 6000, nullptr})) return;
        if (pilot.nearest_enemy() < fltest::kDanger) return pilot.voyage.skirmish().hunt(true);
    }
    const std::string objective = pilot.story().objective();
    // Back to the Osiris (M13) nomads come without end: a ship that has to see its wing through cannot stay in among
    // them, it draws back to recharge and comes in again.
    if (objective == "escort_sinclair" && pilot.draws_back({30, 4000, nullptr})) return;
    if (objective == "mlog_mission_accept") siege.restart();  // the mission begins (again)
    if (pilot.reload && siege.too_late(pilot) && pilot.reload()) return;
    if (const fl::Fighter* ship = capital(pilot)) {
        if (objective == "mlog_destroy_the_shield" && siege.flies(pilot, *ship)) return;
        if (pilot.story().name() == "M12" && over_the_lair(pilot, ship->ship.position, kGunRange)) return;
        if (pilot.story().objective() == "Cap1") return fire_from_the_hollow(pilot, *ship);
        return attack(pilot, *ship);
    }
    if (const fl::Fighter* ship = second_ship(pilot)) {
        const fl::Vec3 at = pilot.voyage.space().ship().position;
        return pilot.fly_to_point(at + fl::normalize(at - ship->ship.position) * 4000, 100);
    }
    travel(pilot);
}

Autopilot m11_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.pictures = "m11";
    pilot.room = wanted_room;
    pilot.talks = talks;
    pilot.keeps_up = true;
    const auto unstick = std::make_shared<Unstick>();
    const auto siege = std::make_shared<Siege>();
    pilot.flees = [unstick](const Autopilot& at) {
        return (*unstick)(at) || escaping(at) || to_the_airlock(at) || capital(at) || second_ship(at) ||
               too_early(at) || holds_out(at);
    };
    pilot.flight = [unstick, siege](Autopilot& own) { fly(own, own.time < unstick->until, *siege); };
    return pilot;
}

}  // namespace

fltest::Autopilot fltest::pilot_m11_m13(fl::Voyage& voyage) {
    return m11_pilot(voyage);
}
