// The fight without a screen: ships with hull, shield, energy and the guns of their loadout, shots that fly, hit,
// damage and destroy, and orders for the ships a computer flies. Time comes in the ticks of the flight model, so a
// fight runs the same every time. Needs no game data: the ships are given as data (data/combat_data.h).
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "data/combat_data.h"
#include "game/combat_pilot.h"

namespace fl {

class Archive;

constexpr int kNeutral = -1;  // a side nobody picks as an enemy

enum class Task { Idle, Attack, Goto, Formation };

struct Orders {
    Task task = Task::Idle;
    int other = 0;       // the ship to attack or to follow, 0 for the nearest enemy
    Vec3 point;          // where to go, or the offset in the formation
    float arrive = 100;  // of Goto: this close is there
    bool cruise = true;  // of Goto: may use the cruise engine
};

// A member added here or to ShipSpec goes into the save too: game/state_io.h.
struct Fighter {
    ShipSpec spec;
    int side = 0;
    ShipState ship;
    float hull = 0, shield = 0, energy = 0;
    double shield_down = 0;  // how long the collapsed shield stays off
    bool alive = true;
    bool cloaking = false;            // what its cloaking device was told last, see Battle::set_cloaked
    float cloak = 0;                  // how far it has vanished, 0..1
    float floor = 0;                  // share of the full hull that damage does not take it below
    bool player_passes = false;       // the floor does not hold the player's shots back
    int repairs = 0, batteries = 0;   // left of the repair kits and shield batteries
    std::map<std::string, int> ammo;  // missiles, mines and countermeasures left, by the nickname of the ammunition
    // The bay is open and the shield lets everything through. Not in the save: who flies the ship says it every tick.
    bool shield_lowered = false;
    // Its pilot watches a camera of the mission: the hull takes no damage. Not in the save: said every tick.
    bool spared = false;
    bool external = false;  // the caller flies it and pulls its trigger
    bool player = false;    // the pilot data of who shoots at it applies
    Orders orders;
    Preferences prefers;        // of a computer pilot the data names
    Gunnery gunnery;            // how a computer pilot shoots
    Helm helm;                  // of the last tick, or what the caller set
    bool breaking = false;      // of the attack run
    std::vector<double> ready;  // per gun, when it can fire again

    bool cloaked() const { return cloak >= 1; }  // nobody sees it and it sees no enemy
};

struct Shot {
    int id = 0;
    int owner = 0;
    size_t mount = 0;  // of the owner's gun
    Weapon kind = Weapon::Gun;
    GunArch gun;     // what it was fired from: a missile steers, a mine drifts by it
    int target = 0;  // of a missile: the ship it follows, 0 for none
    int decoy = 0;   // or the countermeasure it follows instead
    Vec3 position, velocity;
    double age = 0;
    double lifetime = 0;
    float hull_damage = 0, energy_damage = 0;
    std::string weapon_type, projectile_effect, hit_effect;
};

struct BattleEvent {
    enum class Type { Fired, Empty, Hit, Destroyed, Appearing, Vanishing };
    Type type = Type::Fired;
    int ship = 0;  // who fired, who was hit, who is gone
    int by = 0;    // the attacker of a hit or of a destroyed ship
    Vec3 position;
    std::string weapon;     // Fired and Empty
    std::string effect;     // an [Effect] name: muzzle flash, impact, explosion or cloak
    bool shielded = false;  // a hit the shield took
};

// How many launches of this kind a ship has left, by the ammunition of its mounts.
int ammo_left(const Fighter& ship, Weapon kind);

// What a pilot sees when `own` attacks `target`.
Engagement engagement_of(const Fighter& own, const Fighter& target);

// The clamp until a mission sets another, as in the original.
constexpr int kUsualAttackers = 2;

class Battle {
public:
    explicit Battle(DamageRules rules = {}) : rules_(std::move(rules)) {}

    // Returns the ship's id, always above 0. A ship starts undamaged and idle.
    int add(const ShipSpec& spec, int side, const ShipState& state);
    void remove(int id);
    void clear();
    void clear_shots();

    // Orders for a ship the battle flies. Unknown ids are ignored.
    void attack(int id, int target);  // target 0: the nearest enemy, then the next one
    void go_to(int id, Vec3 point);
    void order(int id, const Orders& orders);
    void follow(int id, int leader, Vec3 offset);
    void idle(int id);

    void set_preferences(int id, const Preferences& prefers);
    void set_gunnery(int id, const Gunnery& gunnery);

    // For a ship somebody else flies: the battle then only shoots for it and takes its damage.
    void fly_outside(int id);
    void set_player(int id);  // the pilots' gunnery counts against it, and the clamp of attackers
    void fly_inside(int id);  // the battle flies it again
    void set_state(int id, const ShipState& state);
    void set_trigger(int id, const Trigger& trigger);
    void lower_shield(int id, bool lowered);                        // it keeps its strength
    void protect(int id, float floor, bool player_passes = false);  // see Fighter; floor 1: no hull damage
    void spare(int id, bool spared);                                // see Fighter
    // While more than `most` computer pilots go for `id`, the others turn to somebody else in reach. They look once a
    // second; without anybody else they stay, and all of them fire.
    void clamp_attackers(int id, int most);
    // How `of` sees `toward`, whatever their sides say.
    void set_hostile(int of, int toward, bool hostile);
    // Has the cloaking device of a ship hide or show it, over the seconds of its CloakStats; without one nothing
    // happens. Only while it is wholly cloaked a ship is nobody's enemy, has none, is not drawn and cannot be hit:
    // half cloaked it fights like any other. A ship with a device starts cloaked. All as in the original
    // (docs/original.md).
    void set_cloaked(int id, bool cloaked);
    void set_hull(int id, float hull);  // a full hull of this strength
    void heal(int id, float share);     // of the full hull, may be negative; never below a sliver
    // What a player does with a key: uses as many as it takes to fill up. false if none is left or needed.
    void set_health(int id, float share);  // what is left of its full hull, 0..1
    bool use_repair_kits(int id);
    // The repair kits, shield batteries and ammunition of a ship become those of `hold`: its hold changed under way.
    void stock(int id, const ShipSpec& hold);
    bool use_batteries(int id);  // also brings a fallen shield back
    void restore(int id);        // hull, shield, energy and ammunition full, alive again; used kits stay used

    void step();          // one tick of kTick
    void io(Archive& a);  // all but the rules, written or read back

    const Fighter* find(int id) const;                    // nullptr if there is none
    size_t known_pairs() const { return views_.size(); }  // of set_hostile
    const std::map<int, Fighter>& fighters() const { return fighters_; }
    // Has `shape` give every ship its hulls again: io() reads them without.
    void shape_all(const std::function<void(ShipSpec&)>& shape);
    const std::vector<Shot>& shots() const { return shots_; }
    int nearest_enemy(int id) const;  // 0 if there is none
    // Whom a computer pilot goes for: the nearest, but see its preferences for a transport. 0 if there is none.
    int pick_enemy(int id) const;
    bool hostile(int a, int b) const;
    double time() const { return static_cast<double>(ticks_) * kTick; }
    std::vector<BattleEvent> take_events();

private:
    Fighter* fighter(int id);
    Helm think(int id, Fighter& own) const;
    void man_turrets(int id, Fighter& own) const;  // of a warship
    // The nearest enemy of this type ("" or "anything": any) within `reach`.
    int nearest_of(int id, const std::string& type, float reach) const;
    Helm fight(int id, Fighter& own) const;
    void open_fire(Trigger& trigger, const Fighter& own, const Fighter& target, int id) const;
    void spread(Trigger& trigger, const Fighter& own, const Fighter& target, int id) const;
    int choose_again(int id, const Fighter& own) const;  // clamp_attackers: whom it goes for from now on
    static void fade(Fighter& own);                      // the cloak, one tick
    void shoot(int id, Fighter& own);
    void shoot_turrets(int id, Fighter& own);  // of a solar: each for itself
    std::vector<std::pair<float, int>> enemies_in_reach(int id, const Fighter& own, float range) const;
    void launch(int id, Fighter& own, size_t mount);
    void move_shots();
    int struck(const Shot& shot, Vec3 to) const;  // the ship on the way of the shot, 0 for none
    void damage(int id, const Shot& shot, Vec3 at);
    // battle_weapons.cpp: missiles, mines and countermeasures.
    int lock_for(int id, const Fighter& own, const GunArch& gun) const;
    void steer(Shot& shot);  // thrust, drag and the seeker
    void steer_mine(Shot& shot);
    bool seek_point(Shot& shot, Vec3& point);
    int near_victim(const Shot& shot, Vec3 at) const;  // the ship its fuse sees, 0 for none
    void blast(const Shot& shot, Vec3 at, int victim);
    bool spent_on_decoy(Shot& shot, Vec3 at);
    bool strike(Shot& shot, Vec3 to);  // true if the shot is gone
    void divert(Shot& shot);
    bool chased(int id) const;                                                // a missile is after the ship
    void order_launches(int id, const Fighter& own, Trigger& trigger) const;  // computer pilots: missiles

    DamageRules rules_;
    std::map<int, Fighter> fighters_;
    std::map<std::pair<int, int>, bool> views_;  // set_hostile
    std::vector<Shot> shots_;
    std::vector<BattleEvent> events_;
    int next_id_ = 1, next_shot_ = 1;
    int clamped_ = 0, most_ = kUsualAttackers;  // clamp_attackers
    long long ticks_ = 0;
};

}  // namespace fl
