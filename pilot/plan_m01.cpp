// The story pilot's plans for M01a, M01b and M02.

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "core/text.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/visit.h"
#include "game/voyage.h"
#include "re/vk.h"
#include "story_pilot.h"

namespace {

using fltest::Autopilot;

std::string wanted_room(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    std::string wanted = "Bar";
    if (objective == "mlog_equip") wanted = "Equipment";
    if (objective == "mlog_54747" || objective == "mlog_meetking") wanted = "";  // launch
    if (pilot.story().name() == "M01b") wanted = "";
    const bool offered = pilot.story().name() == "M02" && objective != "meet_juni" && objective != "talk_to_juni";
    if (offered) wanted = "";
    if (offered && fl::same_name(pilot.voyage.docked(), "Li01_03_Base")) return "~";  // the story ends there by itself
    return wanted;
}

bool talks(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    return !(pilot.story().name() == "M02" && objective != "meet_juni" && objective != "talk_to_juni");
}

// Once the objective is to leave, the pirates keep coming: stay with the transport instead of fighting. In M02 it is
// the same on the way to the jump gate: whoever is still after the player is left behind.
bool flees(const Autopilot& pilot) {
    const std::string& objective = pilot.story().objective();
    return objective == "mlog_21890" || objective == "mlog_21855" ||
           (pilot.story().name() == "M02" && objective == "goto_gate");
}

void second_mission(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    if (objective == "nn_22010")
        pilot.fly_with("gmg_leader");
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 600);
    else if (const fl::Fighter* king = story.fleet().fighter("escort"))
        pilot.fly_to_point(king->ship.position, 700);
}

void third_mission(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    fl::Vec3 place;
    if (objective == "meet_juni" || objective == "path" || objective == "talk_to_juni")
        pilot.order_to("dock_ring_Li01_01", re::kVkF3);
    else if (objective.rfind("take_tl", 0) == 0 || objective == "jump" || objective == "dock_li03_to_li01" ||
             objective == "goto_gate" || objective == "return" || objective == "dock_missouri")
        pilot.order_to(story.objective_data()->target, re::kVkF3);
    else if (!story.loot().empty())
        pilot.fly_to_point(story.loot().begin()->second, 60);
    else if (pilot.objective_place(place))
        pilot.fly_to_point(place, 150);
    else if (const fl::Fighter* king = story.fleet().fighter("King"))
        pilot.fly_to_point(king->ship.position, 120);
}

void fly(Autopilot& pilot) {
    const fl::Story& story = pilot.story();
    const std::string& objective = story.objective();
    if (story.name() == "M01b") {
        second_mission(pilot);
    } else if (story.name() == "M02") {
        third_mission(pilot);
    } else if (objective == "mlog_TL1" || objective == "mlog_stop") {
        pilot.order_to("Li01_Trade_Lane_Ring_146", re::kVkF2);
    } else if (objective == "mlog_dockTL") {
        pilot.order_to("Li01_Trade_Lane_Ring_146", re::kVkF3);
    } else if (objective == "mlog_21870") {
        pilot.order_to("Li01_02_dock_ring", re::kVkF3);
    } else if (objective == "mlog_meettransports" || objective == "mlog_21850" || objective == "mlog_21855" ||
               objective == "mlog_21860" || objective == "mlog_21865" || objective == "mlog_21890") {
        pilot.fly_with("transport1");
    }
}

Autopilot story_pilot(fl::Voyage& voyage) {
    Autopilot pilot(voyage);
    pilot.room = wanted_room;
    pilot.talks = talks;
    pilot.flees = flees;
    pilot.flight = fly;
    return pilot;
}

}  // namespace

fltest::Autopilot fltest::pilot_m01_m02(fl::Voyage& voyage) {
    return story_pilot(voyage);
}
