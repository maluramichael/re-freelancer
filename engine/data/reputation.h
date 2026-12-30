// Reputation with the factions: what a ship's group is, how the groups feel about each other, how much a kill or a
// mission moves the player's standing, and the attitude a standing gives. All of it is a function of three files under
// DATA/MISSIONS and DATA/initialworld.ini; docs/formate.md says what the files give and what is assumed.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "data/install.h"

namespace fl {

// What the player does that moves a standing, as `empathy.ini` names it.
constexpr const char* kKill = "object_destruction";
constexpr const char* kMissionDone = "random_mission_success";
constexpr const char* kMissionFailed = "random_mission_failure";
constexpr const char* kMissionAborted = "random_mission_abortion";

struct Faction {
    std::string nickname;  // "li_n_grp", lower case
    bool lawful = true;
    std::map<std::string, float> events;   // `empathy.ini` event name to the change at the group itself
    std::map<std::string, float> empathy;  // other group to the share of that change it feels too
    std::map<std::string, float> toward;   // `initialworld.ini`: how this group feels about each other group
    std::vector<std::string> ships;  // NPCShipArch nicknames of `faction_prop.ini`; several groups can fly the same
    std::map<std::string, std::string> formations;  // class of a formation ("fighters") to its shape in formations.ini
};

struct FactionBook {
    std::map<std::string, Faction> groups;
    std::map<std::string, std::string> ship_group;     // NPCShipArch nickname to the last group with it
    std::map<std::string, std::string> loadout_group;  // loadout to group, through the NPCShipArch that names it

    const Faction* find(const std::string& group) const;             // nullptr if unknown, any case
    std::string group_of_loadout(const std::string& loadout) const;  // "" if no ship of a group flies it
};

// Throws std::runtime_error if a listed file cannot be read.
FactionBook load_factions(const Install& install);

enum class Attitude { Hostile, Neutral, Friendly };

// Standings run from -1 to 1. Assumed: hostile at or below -0.6, friendly at or above 0.6 (the files' own values for
// enemies and friends are -0.65 and 0.65).
Attitude attitude_of(float standing);

// How a mission file writes a standing: a number, or a word such as REP_HOSTILE_MAXIMUM (content.dll 0x06ec9530).
// Returns false for any other word, then `out` is 0.
bool standing_of(const IniValue& value, float& out);

struct Reputation {
    std::map<std::string, float> standing;  // by group, what is missing is 0

    float of(const std::string& group) const;
    Attitude attitude(const std::string& group) const { return attitude_of(of(group)); }
};

// The standings of a citizen of `home` ("li_n_grp"): that group's row of `initialworld.ini`. A new game takes those of
// EXE/NewPlayer.FL instead (load_new_player), this is what stands without them.
Reputation start_reputation(const FactionBook& book, const std::string& home);

// The player does `event` to `group`: its own standing changes by the event's value, every other group's by the value
// times the share its row of `empathy.ini` gives that group. Clamped to -1..1. Returns false for an unknown group or
// event, then nothing changes.
bool happen(const FactionBook& book, Reputation& reputation, const std::string& group, const std::string& event);

}  // namespace fl
