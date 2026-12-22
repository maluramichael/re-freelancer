// A story mission as DATA/MISSIONS/<name>/<name>.ini describes it: triggers, ships, solars, formations, order lists,
// dialogs and objectives (docs/formate.md). Plain data; game/mission runs it.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/math.h"
#include "data/install.h"

namespace fl {

// A condition or action of a trigger, its name without "Cnd_" or "Act_".
struct MissionCall {
    std::string name;
    std::vector<IniValue> args;
};

struct MissionTrigger {
    std::string nickname;
    std::string system;
    bool active = false;  // InitState = ACTIVE
    bool repeatable = false;
    std::vector<MissionCall> conditions;
    std::vector<MissionCall> actions;
};

// A turn as a quaternion; the order w, x, y, z in the files is assumed.
struct MissionTurn {
    float w = 1, x = 0, y = 0, z = 0;
};

struct MissionPlace {
    Vec3 position;
    MissionTurn turn;
    float radius = 0;
    bool placed = false;  // position is given
    bool turned = false;  // turn is given
};

// "rel_pos = a, thing, b": somewhere around that thing; a and b are taken as the least and greatest distance (assumed).
struct MissionNear {
    std::string thing;
    float least = 0;
    float most = 0;
};

struct MissionShip {
    std::string nickname;
    std::string npc;
    std::vector<std::string> labels;
    MissionPlace place;
    MissionNear near_to;
    std::string arrival;  // the object the ship comes out of, "" if none
    int arrival_dock = 0;
    bool jumper = false;
    bool random_name = false;
    std::string orders;              // init_objectives: an order list, "" or "no_ol" for none
    std::vector<MissionCall> cargo;  // name of the good, its count as the only value
};

struct MissionSolar {
    std::string nickname;
    std::vector<std::string> labels;
    std::string system, faction, archetype, loadout, base, pilot, voice, visit;
    std::vector<std::string> costume;
    int name_ids = 0;
    MissionPlace place;
};

struct MissionFormation {
    std::string nickname;
    std::string shape;  // as in DATA/MISSIONS/formations.ini
    std::vector<std::string> labels;
    std::vector<std::string> ships;  // the first one leads
    MissionPlace place;
    MissionNear near_to;
};

struct MissionNpc {
    std::string nickname;
    std::string affiliation;
    std::string arch;  // NPCShipArch of the mission's npcships.ini
    std::string ship;  // ship_archetype and loadout of that arch, "" if it was not found
    std::string loadout;
    std::string pilot;     // [Pilot] of DATA/MISSIONS, "" for none
    bool fighter = false;  // its state_graph is FIGHTER: it attacks what is hostile
    std::string voice;
    std::vector<std::string> costume;  // head, body, accessory
    int name_ids = 0;
};

enum class MissionOrderKind {
    GotoPoint,
    GotoShip,
    GotoSpline,
    Dock,
    Follow,
    FollowPlayer,  // the shape of a formation the player leads, then the ships that join it
    StayInRange,
    StayOutOfRange,
    MakeFormation,
    BreakFormation,
    Delay,
    Avoidance,
    Priority,
    Lifetime,
    Idle  // stands still
};

// One step of an order list. Which fields count depends on the kind; `args` keeps the line as written.
struct MissionOrder {
    MissionOrderKind kind = MissionOrderKind::Delay;
    std::string travel;              // goto, goto_cruise, goto_no_cruise
    std::string target;              // ship or object; the shape of MakeFormation; the word of Priority
    std::vector<std::string> names;  // MakeFormation: the followers. Dock: the ring to leave a trade lane at
    std::vector<Vec3> points;        // GotoPoint, StayInRange around a point: one; GotoSpline: four
    Vec3 offset;                     // Follow
    float range = 0;
    double seconds = 0;  // Delay, Lifetime (unit assumed)
    bool on = false;     // Avoidance
    std::vector<IniValue> args;
};

struct MissionOrderList {
    std::string nickname;
    std::vector<MissionOrder> orders;
};

struct MissionLine {
    std::string speaker;
    std::string listener;
    std::string line;  // nickname of the voice line
    double pause = 0;  // seconds before it (assumed)
};

struct MissionDialog {
    std::string nickname;
    std::string system;
    std::vector<MissionLine> lines;
};

struct MissionObjective {
    std::string nickname;
    std::string kind;  // ids, navmarker, rep_inst
    std::string system;
    int ids = 0;  // text numbers
    int ids_more = 0;
    Vec3 position;
    std::string target;  // rep_inst: the object meant
};

struct MissionLoot {
    std::string nickname;
    std::string archetype;
    std::string near_to;
    Vec3 offset;
    Vec3 position;  // where it lies in the system when it hangs on no object
    bool placed = false;
    int amount = 1;
};

struct Mission {
    std::string name;
    std::string ship_file;  // npc_ship_file, relative to DATA
    int title_ids = 0;
    int offer_ids = 0;
    int reward = 0;  // credits on success; only M01a names one
    std::vector<MissionTrigger> triggers;
    std::vector<MissionShip> ships;
    std::vector<MissionSolar> solars;
    std::vector<MissionFormation> formations;
    std::vector<MissionNpc> npcs;
    std::vector<MissionOrderList> order_lists;
    std::vector<MissionDialog> dialogs;
    std::vector<MissionObjective> objectives;
    std::vector<MissionLoot> loot;
    std::vector<IniSection> encounters;  // [MsnRandEnc], not read further
    std::vector<std::string> behaviors;  // nicknames of the [MetaBehavior]s, not read further
    std::set<std::string> unknown;       // sections, entries and orders nothing here reads
};

// First one of that name, ignoring case; nullptr if there is none.
template <class Named>
const Named* find_named(const std::vector<Named>& list, const std::string& name);

Mission parse_mission(const std::vector<IniSection>& sections);
// DATA/MISSIONS/<name>/<name>.ini with the ships of its npcships files. Throws std::runtime_error if it is missing.
Mission load_mission(const Install& install, const std::string& name);

// The places of DATA/MISSIONS/formations.ini by nickname in lower case: slot 0 leads, +Z is behind the nose.
using FormationShapes = std::map<std::string, std::vector<Vec3>>;
FormationShapes load_formation_shapes(const Install& install);

extern template const MissionTrigger* find_named(const std::vector<MissionTrigger>&, const std::string&);
extern template const MissionShip* find_named(const std::vector<MissionShip>&, const std::string&);
extern template const MissionSolar* find_named(const std::vector<MissionSolar>&, const std::string&);
extern template const MissionFormation* find_named(const std::vector<MissionFormation>&, const std::string&);
extern template const MissionNpc* find_named(const std::vector<MissionNpc>&, const std::string&);
extern template const MissionOrderList* find_named(const std::vector<MissionOrderList>&, const std::string&);
extern template const MissionDialog* find_named(const std::vector<MissionDialog>&, const std::string&);
extern template const MissionObjective* find_named(const std::vector<MissionObjective>&, const std::string&);
extern template const MissionLoot* find_named(const std::vector<MissionLoot>&, const std::string&);

}  // namespace fl
