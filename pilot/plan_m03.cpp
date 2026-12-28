// The story pilot's plans for M03 and M04.

#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "assets/ini.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/texts.h"
#include "game/mission.h"
#include "game/voyage.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;
using fltest::kF3;

std::string system_of(const Autopilot& pilot) {
    return pilot.voyage.space().sector().system;
}

// To a thing of another system: through the jump gate that leads there.
bool through_gate(Autopilot& pilot, const std::string& system) {
    if (fl::same_name(system_of(pilot), system)) return false;
    pilot.order_to(system_of(pilot) + "_to_" + system, kF3);
    return true;
}

// ---- M03

// The pirates of the convoy kill the starting ship in seconds, so the player draws them off: ahead of the convoy to
// where they come from, then back east, away from the transports, while the escort shoots them down.
constexpr fl::Vec3 kAmbush = {-31800, 0, 61500}, kAway = {-20000, 0, 62000};
constexpr float kWatch = 3500;  // the distance from which the player watches the battle of the big ships

// Where an objective of the mission file puts the player, whether it is the current one or not.
fl::Vec3 objective_at(const Autopilot& pilot, const std::string& nickname) {
    const fl::MissionObjective* found = fl::find_named(pilot.story().runner().mission().objectives, nickname);
    return found ? found->position : fl::Vec3{};
}

std::string m03_room(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    if (fl::same_name(pilot.voyage.docked(), "Li01_01_Base")) {
        if (waits(pilot, "chs_lonn_city")) return "Cityscape";
        if (waits(pilot, "chs_bart_bar")) return "Bar";
        return waits(pilot, "spe_to_ca") ? "" : "~";
    }
    return objective == "mlog_meet_juni_in_the_bar" ? "Bar" : "";
}

// Who was shot down at the pirates once knows the ambush and does not fly ahead into it.
void ahead_of_the_convoy(Autopilot& pilot) {
    if (pilot.voyage.losses() == 0) pilot.fly_to_point(kAmbush, 150);
}

// The way from the gate ships are launched from to the wing leads through the ring, and a ship in formation does not
// fly around anything: a player who stands against it backs off and joins again from above.
void join_walker(Autopilot& pilot) {
    const fl::ShipState& ship = pilot.voyage.space().ship();
    const bool stands = ship.cruise >= 0 && fl::length(ship.velocity) <= 5;
    if (pilot.story().formation().empty() || !stands) return pilot.fly_with("walker");
    pilot.voyage.cancel();
    pilot.aside = ship.position + fl::transform_direction(ship.rotation, {0, 0.5f, 1}) * 3000.0f;
    pilot.aside_until = pilot.time + 15;
}

void m03_fly(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    const fl::MissionObjective* data = story.objective_data();
    if (objective == "path" && data && !data->target.empty()) {
        if (!through_gate(pilot, data->system)) pilot.order_to(data->target, kF3);
    } else if (waits(pilot, "spe_to_ca") || waits(pilot, "lcp_to_ca")) {
        through_gate(pilot, "Li02");
    } else if (objective == "mlog_take_the_tradelane_to_san_diego" && data) {
        pilot.order_to(data->target, kF3);
    } else if (objective == "mlog_proceed_to_the_third_buoy") {
        ahead_of_the_convoy(pilot);
    } else if (objective == "mlog_defend_the_convoy") {
        pilot.fly_to_point(kAway, 100);
    } else if (objective == "mlog_meet_up_with_convoy" ||
               objective == "mlog_head_to_the_entrance_of_tha_barrera_passage" ||
               objective.find("buoy") != std::string::npos) {
        pilot.fly_with("transport1");
    } else if (objective == "mlog_proceed_to_willard_station" || objective == "mlog_land_on_willard") {
        // Until the convoy is there the station is shut: the player stays with the transports.
        if (pilot.voyage.space().permits().may_dock("Li02_04"))
            pilot.order_to("Li02_04", kF3);
        else
            pilot.fly_with("transport1");
    } else if (objective.rfind("mlog_return_to_ca_minor", 0) == 0 || objective == "mlog_land_on_ca_minor") {
        // The dock is shut until Juni has asked for help there: until then the player flies to it.
        const bool open = pilot.voyage.space().permits().may_dock("Li02_02_dock_ring");
        pilot.order_to("Li02_02_dock_ring", open ? kF3 : fltest::kF2);
    } else if (objective == "mlog_join_up_with_walker") {
        join_walker(pilot);
    } else if (objective == "mlog_respond_to_distress_call" || objective == "mlog_protect_willard_station") {
        // The enemies come to the station and are fought there.
        pilot.fly_to_point(objective_at(pilot, "mlog_respond_to_distress_call"), kWatch);
    }
}

fltest::Autopilot m03_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.room = m03_room;
    pilot.flight = m03_fly;
    pilot.pictures = "m03";
    pilot.flees = [](const Autopilot& at) {
        const std::string& objective = at.story().objective();
        return objective == "mlog_defend_the_convoy" || objective == "mlog_protect_willard_station";
    };
    return pilot;
}

// ---- M04

std::string m04_room(const Autopilot& pilot) {
    if (fl::same_name(pilot.voyage.docked(), "Li01_01_Base") && waits(pilot, "lce_city")) return "Cityscape";
    if (fl::same_name(pilot.voyage.docked(), "Br04_01_Base") && waits(pilot, "lce_arms")) return "Equipment";
    return "";
}

bool takes_lane_or_dock(const std::string& target) {
    const std::string name = fl::lower(target);
    for (const char* part :
         {"trade_lane_ring", "dock_ring", "_to_", "_hole", "station", "iw03_02", "br04_01", "li01_04"})
        if (name.find(part) != std::string::npos) return true;
    return false;
}

// The player is hunted by the wings of the system and runs for the lane, the jump gate, the base; he fights only
// when there is nothing to run to.
bool m04_flees(const Autopilot& pilot) {
    // Three pursuers at once are more than the starting ship takes: with Juni to the friends who are on their way.
    const std::string& now = pilot.story().objective();
    if (now == "nn_defend_yourselves" || now == "nn_survive" || now == "nn_defend_station") return true;
    if (waits(pilot,
              "blow_up_station")) {  // the objective is archived at once: the cruisers of the story are left alone
        const fl::Battle& battle = pilot.voyage.skirmish().battle();
        const int enemy = battle.nearest_enemy(pilot.voyage.skirmish().player());
        return enemy && pilot.story().fleet().name(enemy).rfind("station_cruiser", 0) == 0;
    }
    const fl::MissionObjective* data = pilot.story().objective_data();
    return data && data->kind == "rep_inst" &&
           (takes_lane_or_dock(data->target) || pilot.story().objective() == "nn_tl_to_ft_bush");
}

// The lane out stays shut for a while after the battleship: as long as cruisers are close, keep away from them.
bool warship_near(const Autopilot& pilot, float range) {
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    for (const std::string& name : pilot.story().fleet().names()) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        if (name != "walker" && (ship->spec.type == "cruiser" || ship->spec.type == "capital") &&
            fl::length(at - ship->ship.position) < range)
            return true;
    }
    return false;
}

// The warships that hunt the ship are out to kill it with their turrets: of the spots around the ship the one that is
// farthest from them and not far from the friend it stays with. Until the wing that is on its way is friendly (the
// mission data) that friend is Juni, then the cruiser that deals with the battleship. Flying away without end fails
// the mission: the story stays near the trade lane.
void survive(Autopilot& pilot) {
    const bool waiting = pilot.story().objective() == "nn_defend_yourselves";
    const fl::Fighter* friendly = pilot.story().fleet().fighter(waiting ? "juni" : "walker");
    const fl::Vec3 at = pilot.voyage.space().ship().position;
    const fl::Vec3 home = friendly ? friendly->ship.position : at;
    fl::Vec3 ring = home, onwards = home;  // more than 6600 m from here and the mission is lost
    for (const auto& thing : pilot.voyage.space().sector().things) {
        if (fl::same_name(thing.object.nickname, "Li01_Trade_Lane_Ring_147")) ring = thing.object.position;
        if (fl::same_name(thing.object.nickname, "Li01_Trade_Lane_Ring_148")) onwards = thing.object.position;
    }
    // The battleship is gone: the story goes on at the lane. The ship waits in front of its entrance, so that the dock
    // order takes it straight in when the lane opens; from the side the Navy is on it before it has lined up.
    if (waits(pilot, "take_west_point_trade_lane"))
        return pilot.fly_to_point(ring + fl::normalize(ring - onwards) * 300, 100);
    std::vector<fl::Vec3> hunters;
    float nearest = 1e9f;
    for (const std::string& name : pilot.story().fleet().names()) {
        const fl::Fighter* ship = pilot.story().fleet().fighter(name);
        if ((ship->spec.type != "cruiser" && ship->spec.type != "capital") || name == "walker") continue;
        hunters.push_back(ship->ship.position);
        nearest = std::min(nearest, fl::length(at - ship->ship.position));
    }
    if (waiting && nearest > 2000) return pilot.fly_with("juni");
    fl::Vec3 best = home;
    float score = -1e9f;
    for (int i = 0; i < 27; ++i) {
        const int x = i % 3 - 1, y = i / 3 % 3 - 1, z = i / 9 - 1;
        const fl::Vec3 way{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
        const fl::Vec3 spot = at + fl::normalize(way) * 1500;
        float room = 3000;
        for (const fl::Vec3& hunter : hunters) room = std::min(room, fl::length(spot - hunter));
        const float worth = room - 0.5f * std::max(0.0f, fl::length(spot - home) - 2000) -
                            3 * std::max(0.0f, fl::length(spot - ring) - 4500);
        if (i != 13 && worth > score) best = spot, score = worth;
    }
    pilot.fly_to_point(best, 100);
}

// The station falls whatever the player does, and sixteen fighters are too many for the ships one has by then. What
// counts is to be alive when it is over: round Juni on the cruise engine, inside the 6000 m the story allows.
void circle_juni(Autopilot& pilot) {
    const fl::Fighter* juni = pilot.story().fleet().fighter("juni");
    if (!juni) return;
    constexpr float kRadius = 3800, kAhead = 0.9f;
    const fl::Vec3 off = pilot.voyage.space().ship().position - juni->ship.position;
    const float angle = std::atan2(off.z, off.x) + kAhead;
    pilot.fly_to_point(juni->ship.position + fl::Vec3{std::cos(angle) * kRadius, 0, std::sin(angle) * kRadius}, 100);
}

void m04_fly(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const fl::MissionObjective* data = story.objective_data();
    fl::Vec3 place;
    if (story.objective() == "nn_defend_station") return circle_juni(pilot);
    if (story.objective() == "nn_survive" || story.objective() == "nn_defend_yourselves" ||
        (story.objective() == "nn_tl_to_west_point" && warship_near(pilot, 1500)))
        survive(pilot);
    else if (story.objective() == "nn_tl_to_ft_bush")
        pilot.fly_with("juni");  // the lane is shut: Juni leads to where the story goes on
    else if (data && data->kind == "rep_inst" && takes_lane_or_dock(data->target) &&
             story.objective() != "nn_badlands_jumpgate")  // the gate lets nobody in yet: fly there, Juni follows
        pilot.order_to(data->target, kF3);
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 300);
    else if (waits(pilot, "start") || story.objective() == "path")
        pilot.order_to("Dock_Ring_Li01_01", kF3);
}

fltest::Autopilot m04_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.room = m04_room;
    pilot.flees = m04_flees;
    pilot.flight = m04_fly;
    pilot.pictures = "m04";
    return pilot;
}

}  // namespace

fltest::Autopilot fltest::pilot_m03(fl::Voyage& voyage) {
    return m03_pilot(voyage);
}

fltest::Autopilot fltest::pilot_m04(fl::Voyage& voyage) {
    return m04_pilot(voyage);
}
