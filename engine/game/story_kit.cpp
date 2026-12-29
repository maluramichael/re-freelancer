#include "game/story_kit.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <vector>

#include "core/text.h"
#include "data/mission.h"
#include "game/story.h"

namespace fl {
namespace {

struct Start {
    const char* mission;
    const Outfit* outfit;  // nullptr: the ship of a new game
    int money;             // 0: that of a new game
};
// Rounded from three flights of the whole story on 2026-12-28 (FRL-6382), after what the pilot buys before the mission.
// Mission 3 and 8 leave it next to nothing: there it is enough for a few repairs.
constexpr Start kStarts[] = {{"M01a", nullptr, 0},       {"M01b", nullptr, 2500},    {"M02", nullptr, 10000},
                             {"M03", &kDefender, 2000},  {"M04", &kDefender, 16000}, {"M05", &kDefender, 51000},
                             {"M06", &kDefender, 66000}, {"M07", &kDefender, 72000}, {"M08", &kHawk, 5000},
                             {"M09", &kHawk, 55000},     {"M10", &kHawk, 58000},     {"M11", &kAnubis, 115000},
                             {"M12", &kAnubis, 125000},  {"M13", &kAnubis, 135000}};

void fill_up(PlayerState& player, const Hull& hull) {
    if (hull.repair_limit > 0) player.cargo["ge_s_repair_01"] = hull.repair_limit;
    if (hull.battery_limit > 0) player.cargo["ge_s_battery_01"] = hull.battery_limit;
}

std::string word(const MissionCall& call, size_t at) {
    return at < call.args.size() ? call.args[at].text : std::string();
}

bool does(const MissionTrigger& trigger, const char* action, const std::string& what) {
    return std::any_of(trigger.actions.begin(), trigger.actions.end(), [&](const MissionCall& call) {
        return same_name(call.name, action) && same_name(word(call, 0), what);
    });
}

// What a won mission makes of the standings: the SetRep lines of the trigger that ends it well and of the one that
// calls that (missions 2 and 8 have them there), read as Story reads them.
void take_standings(PlayerState& player, const Mission& mission) {
    std::vector<std::string> ends;
    for (const MissionTrigger& trigger : mission.triggers)
        if (does(trigger, "ChangeState", "SUCCEED")) ends.push_back(trigger.nickname);
    for (const MissionTrigger& trigger : mission.triggers) {
        if (std::none_of(ends.begin(), ends.end(), [&](const std::string& end) {
                return same_name(trigger.nickname, end) || does(trigger, "ActTrig", end);
            }))
            continue;
        for (const MissionCall& action : trigger.actions)
            if (same_name(action.name, "SetRep") && same_name(word(action, 0), "Player") && action.args.size() > 2)
                player.reputation[lower(word(action, 1))] = number(action.args[2]);
    }
}

bool begins_with(const std::string& text, const char* start) {
    return text.rfind(start, 0) == 0;
}

}  // namespace

PlayerState with_outfit(PlayerState player, const Catalog& catalog, const Outfit& outfit) {
    const auto package = catalog.packages.find(outfit.package);
    const Hull* hull = package == catalog.packages.end() ? nullptr : catalog.hull(package->second.ship);
    if (!hull) throw std::runtime_error(std::string("the game has no ship ") + outfit.package);
    player.ship = hull->ship;
    player.hull = 1;
    player.equipment = package->second.fittings;
    player.cargo = package->second.hold;
    for (const Slot& slot : hull->slots) {
        if (std::any_of(player.equipment.begin(), player.equipment.end(),
                        [&](const Mounted& mounted) { return mounted.hardpoint == slot.hardpoint; }))
            continue;
        if (begins_with(slot.hardpoint, "hpweapon")) player.equipment.push_back({outfit.gun, slot.hardpoint});
        if (*outfit.thruster && begins_with(slot.hardpoint, "hpthruster"))
            player.equipment.push_back({outfit.thruster, slot.hardpoint});
    }
    fill_up(player, *hull);
    return player;
}

std::string story_mission(const std::string& name) {
    std::string valid;
    for (const Start& start : kStarts) {
        if (same_name(start.mission, name)) return start.mission;
        valid += (valid.empty() ? "" : ", ") + std::string(start.mission);
    }
    throw std::runtime_error("no story mission " + name + ", there are: " + valid);
}

PlayerState story_kit(const Install& install, PlayerState player, const Catalog& catalog, const std::string& mission) {
    const std::string known = story_mission(mission);
    const auto* const start =
        std::find_if(std::begin(kStarts), std::end(kStarts), [&](const Start& s) { return s.mission == known; });
    for (const Start* before = std::begin(kStarts); before != start; ++before) {
        player.done.emplace_back(before->mission);
        take_standings(player, load_mission(install, before->mission));
    }
    if (start->outfit)
        player = with_outfit(std::move(player), catalog, *start->outfit);
    else if (const Hull* hull = start->money > 0 ? catalog.hull(player.ship) : nullptr)
        fill_up(player, *hull);
    if (start->money > 0) player.money = start->money;
    return player;
}

}  // namespace fl
