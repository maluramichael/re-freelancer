// What a running mission asks of the game, and what the game tells it back. The only tie between game/mission and the
// rest: no drawing, flight model or sound on this side. Names are the nicknames of the mission's ships and solars, of
// the objects of the system, or "Player". Labels and formation names are resolved before they get here.
#pragma once
#include <string>
#include <vector>

#include "data/mission.h"

namespace fl {

// A ship or solar to put into the world. Spawning a name that is already there replaces it.
struct MissionSpawn {
    std::string nickname;
    const MissionShip* ship = nullptr;  // one of ship and solar
    const MissionSolar* solar = nullptr;
    const MissionNpc* npc = nullptr;  // of a ship: its archetype, loadout, faction and voice
    MissionPlace place;               // may be unplaced: then by ship->near_to or ship->arrival
    const MissionFormation* formation = nullptr;
    int slot = 0;                              // place in the formation, 0 leads; `place` is that of the leader
    const MissionOrderList* orders = nullptr;  // what it starts with
};

struct MissionComm {
    std::string line;     // nickname of the voice line, given back in CommDone
    std::string speaker;  // a ship; over the ether the nickname of a voice
    std::string listener;
    bool ether = false;                // from someone without a ship in sight, shown with a face
    int name_ids = 0;                  // ether: the speaker's name
    std::vector<std::string> costume;  // ether: head, body, accessory
};

// What the player may do. `except` lists where it stays allowed (docks) or the rings of the allowed stretch.
struct MissionPermit {
    enum class What { Dock, TradeLane };
    What what = What::Dock;
    bool allowed = true;
    std::vector<std::string> except;
};

enum class MissionObjectiveShown { Current, History };

enum class MissionRemoval { Explode, Silent };

// Everything else a mission asks for. `args` is the line as written, for the per-ship kinds without the ship.
enum class MissionActKind {
    // one call per ship, `target` names it
    Invulnerable,  // on, second flag (both meanings assumed), share of the damage ignored
    AdjHealth,     // share of the full health, may be negative
    Cloak,         // on
    Fuse,          // name of the fuse (fires, explosions)
    Lifetime,      // seconds until it vanishes (unit assumed)
    Mark,          // 1 marks as mission target, 0 takes it away
    Orient,        // quaternion w, x, y, z
    Jumper,        // may it use jump gates, on
    FriendlyFire,  // the ship does not hurt its friends
    Priority,      // ALWAYS_EXECUTE (does not stop to fight) or NORMAL
    MetaBehavior,  // the name of a [MetaBehavior]
    // for the game as a whole, `target` is empty
    LockDock,
    EnableManeuver,
    LockManeuvers,
    DisableTradelane,
    Music,
    Sound,
    Scene,
    RevertCamera,
    StaticCamera,
    AddScene,  // a room script; the game answers with SceneDone, an offer also with OfferAnswered
    RemoveScene,
    AddAmbient,
    RemoveAmbient,
    Popup,  // title text, body text, button; answered by PopupClosed
    NagLeaving,
    NagTowards,
    NagOff,
    NagGreet,
    NagClamp,
    LogEntry,
    ObjectivePath,  // text, text, the thing, its system: the way to a thing as an objective
    OfferHack,      // keeps an offer on a base open
    RemoveCargo,    // a loot taken before
    Reputation,     // with whom, how much
    ObjectiveState,
    ObjectiveHidden,
    GiveObjectives,
    Save,  // trigger to resume at, text number
    Money,
    SetShip,
    OfferText,
    TitleText,
    SpawnLoot,
    ForceLand,  // puts the player on that base; answered by SpaceExit and BaseEnter
    RandomPop,
    RandomPopSphere,
    RandomPopAttacks,
    HostileClamp,
    GcsClamp,
    EnemyClamp,
    Encounter,
    EncounterOff,
    LaneRaids,    // random attacks in trade lanes on or off
    DockRequest,  // the player's ship asks that object for a dock
    PlayerIdle,
    Debug
};

struct MissionAct {
    MissionActKind kind = MissionActKind::Debug;
    std::string target;
    std::vector<IniValue> args;
};

class MissionWorld {
public:
    MissionWorld() = default;
    MissionWorld(const MissionWorld&) = default;
    MissionWorld& operator=(const MissionWorld&) = default;
    MissionWorld(MissionWorld&&) = default;
    MissionWorld& operator=(MissionWorld&&) = default;
    virtual ~MissionWorld() = default;

    virtual void spawn(const MissionSpawn& spawn) = 0;
    // Take a ship out. The game reports no Destroyed for it; the mission posts that itself.
    virtual void remove(const std::string& name, MissionRemoval removal) = 0;
    virtual void give_orders(const std::string& ship, const MissionOrderList& orders) = 0;
    virtual void place(const std::string& ship, const MissionPlace& place) = 0;
    // How `of` sees `toward`, -1 hostile to 1 friendly. Also for ships not spawned yet: keep it by name.
    virtual void set_attitude(const std::string& of, const std::string& toward, float attitude) = 0;
    // false if there is no such thing in the player's system right now.
    virtual bool position(const std::string& name, Vec3& out) const = 0;
    // Whether the player is in this system now. A world of one system says yes.
    virtual bool player_in(const std::string&) const { return true; }
    // 0 to 1 of the full health.
    virtual float health(const std::string& name) const = 0;
    // Play after the lines already waiting; post CommDone with the line once, also if it cannot be heard.
    virtual void say(const MissionComm& comm) = 0;
    virtual void show_objective(const MissionObjective& objective, MissionObjectiveShown shown) = 0;
    virtual void permit(const MissionPermit& permit) = 0;
    // false if the game does not do this (yet): the mission keeps a list of those.
    virtual bool act(const MissionAct& act) = 0;
};

// How a ship was lost that did not blow up: it docked, its time was up, or the mission took it away.
constexpr const char* kSilentLoss = "SILENT";

// What happened. The fields a, b, c are named per type.
struct MissionEvent {
    enum class Type {
        CommDone,           // a line
        Destroyed,          // a ship or solar, b who did it, c kSilentLoss if it vanished without an explosion
        Hit,                // a target, b shooter: one projectile
        SpaceEnter,         // the player is in space: after a launch, or when a mission starts there
        SpaceExit,          // the player left space
        BaseEnter,          // a base; also when a mission starts on one
        BaseExit,           // a base
        RoomEnter,          // a room, b base
        CharacterSelected,  // a character, b room, c base
        PlayerLaunched,     // the player leaves a base: comes before SpaceEnter (M12 arms the arrival with it)
        LaunchDone,         // a ship ("Player"), b base, c the dock object of the base (M11 names that one); after
                            // SpaceEnter (M05 arms the wait for it with SpaceEnter)
        LaneEntered,        // a ship, b ring it is at, c next ring: at the start and at every ring passed
        LaneLeft,           // a ship, b ring it got on at, c ring it left at
        Maneuver,           // a "Dock" or "formation", b target ("inverse": formation broken off)
        SystemEnter,        // a system, b ship
        PlayerSystemEnter,  // a system the player came into, b the one they left
        JumpDone,           // a system the player jumped into, after the ships came along
        SystemExit,         // the player left a system
        RoomExit,           // a room, b base
        CargoScanned,       // a ship that scanned, b the ship it scanned
        LootTaken,          // a loot, b who took it
        SceneDone,          // a file of AddScene
        OfferAnswered,      // a "accept" or "reject"
        PopupClosed,
        EncounterLaunched  // a name of [MsnRandEnc]; the game has no random encounters yet, so this never comes
    };
    Type type = Type::CommDone;
    std::string a, b, c;
};

}  // namespace fl
