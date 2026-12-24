// What a ship brings into a fight, read from the INI files Freelancer.ini lists: hull from shiparch.ini, shield, power
// and guns from its loadout, the places of the guns from its model, and the few rules of damage (docs/formate.md).
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "assets/solid.h"
#include "data/arsenal.h"
#include "data/flight_stats.h"
#include "data/install.h"
#include "data/loadout.h"
#include "data/moving.h"

namespace fl {

// [ShieldGenerator]. A ship without one has a capacity of 0.
struct ShieldStats {
    float capacity = 0;
    float regeneration = 0;       // per second
    float offline_threshold = 0;  // share of the capacity the shield comes back with
    double rebuild_delay = 0;     // how long a collapsed shield stays off
    float constant_draw = 0;      // energy per second while it is up
    float rebuild_draw = 0;       // energy per second while it is off
    std::string type;             // what the weapon modifiers name
};

// [Power].
struct PowerStats {
    float capacity = 0;
    float recharge = 0;  // per second
};

struct GunMount {
    std::string weapon;  // nickname of the gun, lower case
    GunArch gun;
    Vec3 muzzle;                        // in the ship's own space
    Mat4 seat;                          // the hardpoint it is mounted on, in the ship's own space
    float turn_low = 0, turn_high = 0;  // how far it can turn there, radians
    float lift_low = 0;  // of a solar's turret: how far down its barrel goes, radians; up it goes all the way
};

// [CloakingDevice]. The original means the ship by "in" and "out", not the cloak: cloakin_* belongs to appearing,
// cloakout_* to vanishing (docs/original.md).
struct CloakStats {
    bool fitted = false;
    double appear_time = 0, vanish_time = 0;   // seconds
    std::string appear_effect, vanish_effect;  // [Effect] names, "" for none
};

struct ShipSpec {
    std::string arch;  // shiparch nickname
    std::string type;  // of shiparch: fighter, freighter, transport, gunboat, cruiser, capital; lower case
    FlightStats flight;
    float hull = 0;
    float radius = 10;  // the ball shots hit
    // The hulls shots hit instead of the ball, in the ship's own space: of warships and solars, whose ball would
    // swallow what flies or stands beside them. nullptr: the ball.
    std::shared_ptr<const std::vector<Solid>> solids;
    ShieldStats shield;
    PowerStats power;
    std::vector<GunMount> guns;
    std::string explosion_effect;  // an [Effect] name, "" for none
    // Repair kits and shield batteries of the loadout, and what one of them gives back.
    int repairs = 0, batteries = 0;
    float repair_hull = 0, battery_shield = 0;
    // Missiles, mines and countermeasures in the hold by the nickname of their ammunition, lower case.
    std::map<std::string, int> ammo;
    // For loot and what glows on it: all the equipment fitted and all the cargo by lower-case nickname, and the
    // difficulty of its pilot (the "dN" of the NPCShipArch that names the loadout, 1 if none does).
    std::vector<Mounted> fitted;
    std::map<std::string, int> cargo;
    int level = 1;
    float tractor_range = 0;  // a tractor beam reaches this far (0: the ship has none)
    CloakStats cloak;
};

// The first gun that shoots without ammunition: what a pilot plans with. nullptr if there is none.
const GunArch* main_gun(const ShipSpec& spec);

// Whom a computer pilot goes for: the attack_preference lines of the [JobBlock] its [Pilot] names
// (DATA/MISSIONS/pilots_*.ini), in the order of the file: ship type (lower case) and how far it may be.
using Preferences = std::vector<std::pair<std::string, float>>;

// How a computer pilot shoots at the player, from the [GunBlock] its [Pilot] names (gun_id, same files). The defaults
// are for a ship without one.
struct Gunnery {
    double burst = 1.2, pause = 1.2;  // seconds: fire this long, then hold
    float interval = 0;               // seconds between two shots of a gun, 0: as fast as the gun can
    float cone = -1;                  // degrees a shot may miss the aim point by, below 0: not given
    // The turrets of a station fire by themselves, by these values (auto_turret_*). The defaults are the original's
    // for a solar without a pilot (docs/original.md).
    double turret_burst = 1, turret_pause = 0;
    float turret_interval = 0;
    // A missile turret waits this long after a launch (missile_launch_interval_* of the [MissileBlock] missile_id
    // names). Assumption: a solar without a pilot waits only as long as its launcher takes.
    float missile_interval = 0, missile_variance = 0;
    float reach = 1;  // fires from this many times the range of its guns (gun_range_threshold)
    float spread = 1,
          npc_spread = 6;  // the miss is the cone times a random 0..1 to this power: at the player, at others
};

// What is the same for every fight.
struct DamageRules {
    float hull_to_shield = 0.5f;  // share of the hull damage a shield takes from a gun without energy damage
    float gun_cone = 0.7f;        // how far from the nose guns can aim, radians
    std::map<std::string, std::map<std::string, float>> shield_mods;  // weapon type, shield type, factor; lower case

    float modifier(const std::string& weapon_type, const std::string& shield_type) const;
};

class Armory {
public:
    // Reads equipment, loadouts, ship and explosion sections once. Throws std::runtime_error if a file is damaged.
    explicit Armory(const Install& install);

    // Kept until the armory goes. Throws std::runtime_error for an unknown ship or loadout.
    const ShipSpec& spec(const std::string& arch, const std::string& loadout);
    // A ship the player has fitted: the mounted equipment and what the hold carries (nickname to count). Not kept.
    // Throws std::runtime_error for an unknown ship.
    ShipSpec fitted(const std::string& arch, const std::vector<Mounted>& mounted,
                    const std::map<std::string, int>& hold);
    const DamageRules& rules() const { return rules_; }
    // Of a [Pilot] nickname, following `inherit`; empty for an unknown one.
    Preferences preferences(const std::string& pilot) const;
    Gunnery gunnery(const std::string& pilot) const;  // the defaults for an unknown one
    // What a solar (base, platform) brings into a fight: its hull, the shape for the shots, and of the loadout (may be
    // empty) the guns, the power and the cloaking device. It has no flight. false for one that cannot be shot.
    // ponytail: its armour is not read, so it is weaker than in the original.
    bool solar_spec(const std::string& arch, const std::string& loadout, ShipSpec& out);
    // Gives it the hulls its arch has (see ShipSpec::solids); a saved state comes without them.
    void shape(ShipSpec& spec) const;
    // How far the fitted [Scanner] sees, 0 without one. The id of a ship's name, 0 if there is none.
    float scanner_range(const ShipSpec& spec) const;
    std::uint32_t name_ids(const std::string& arch) const;

private:
    struct Fitting {
        std::string equipment, hardpoint;  // lower case
        int cargo = 0;                     // pieces carried, 0: fitted
    };
    struct ArchData {
        float hull = 0;
        std::string explosion;   // nickname of the [explosion]
        std::string type;        // lower case
        std::uint32_t name = 0;  // ids_name
    };
    struct SolarData {
        float hull = 0, radius = 0;
        std::string model;  // as written, relative to DATA
    };
    void read_equipment();
    void read_loadouts();
    void read_ships();
    void read_rules();
    void read_pilots();
    struct PilotData {
        std::string job, gun, missile, inherit;  // lower case
    };
    // The value of this [Pilot] or of the one it inherits from, "" for none.
    std::string pilot_value(const std::string& pilot, std::string PilotData::* field) const;
    void fit(ShipSpec& spec, const std::vector<Fitting>& fittings) const;
    float lift_low(const std::string& weapon);  // by the joint of its model
    void carry(ShipSpec& spec, const Fitting& fitting) const;
    std::shared_ptr<const std::vector<Solid>> hulls_beside(const std::string& model_path) const;

    Install install_;
    std::map<std::string, GunArch> guns_;
    std::map<std::string, ShieldStats> shields_;
    std::map<std::string, PowerStats> powers_;
    std::map<std::string, GunLook> looks_;                  // read with the first solar
    std::map<std::string, float> lift_lows_;                // by weapon
    std::map<std::string, float> repair_kits_, batteries_;  // what one gives back
    std::map<std::string, float> tractors_;                 // reach of the beam
    std::map<std::string, float> scanners_;                 // range
    std::map<std::string, CloakStats> cloaks_;
    std::map<std::string, float> armors_;  // what the hull is multiplied by
    std::map<std::string, int> levels_;    // of the pilots, by loadout
    std::set<std::string> ammo_names_;     // what any gun or dropper uses up
    std::map<std::string, std::vector<Fitting>> loadouts_;
    std::map<std::string, ArchData> ships_;
    std::map<std::string, SolarData> solars_;
    mutable std::map<std::string, std::shared_ptr<const std::vector<Solid>>> hulls_;  // by the path of the model
    std::map<std::string, std::string> explosions_;                                   // nickname to [Effect] name
    std::map<std::string, ShipSpec> specs_, solar_specs_;                             // by "arch/loadout"
    std::map<std::string, PilotData> pilots_;                            // of a [Pilot], by its lower case nickname
    std::map<std::string, Preferences> jobs_;                            // of a [JobBlock]
    std::map<std::string, Gunnery> guns_of_pilots_;                      // of a [GunBlock]
    std::map<std::string, std::pair<float, float>> missiles_of_pilots_;  // of a [MissileBlock]: interval, variance
    DamageRules rules_;
};

}  // namespace fl
