// The fight inside a running flight: the player's ship takes part in a battle, its guns follow the mouse cursor, the
// other ships are drawn around it, and an autopilot can fight with what a player has. A mission adds ships here, gives
// them orders through the battle and reads what happened.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "data/combat_data.h"
#include "data/install.h"
#include "data/loadout.h"
#include "data/reputation.h"
#include "data/texts.h"
#include "game/battle.h"
#include "game/battle_view.h"
#include "game/flight_view.h"
#include "game/loot.h"
#include "game/space.h"
#include "ui/painter.h"

namespace fl {

class Archive;

constexpr int kPlayerSide = 0, kEnemySide = 1;

// What can be heard since the last call, without repeats: the player's guns by weapon nickname, and the cloaking
// devices of ships within range by sound nickname.
struct GunSounds {
    std::vector<std::string> fired, empty, cloaks;
};

// Something the player's scanner has: another ship, a turret platform that shoots at them, a place of the system or a
// crate.
struct Contact {
    enum class Kind { Ship, Platform, Solar, Loot };
    Kind kind = Kind::Ship;
    int id = 0;          // in the battle (ship, platform), the thing of the sector or the crate
    float distance = 0;  // metres
    Attitude attitude = Attitude::Neutral;
    bool important = false;
};

// The buttons above the contact list.
enum class ContactFilter { Important, Ships, Solars, Loot, All };
bool passes(const Contact& contact, ContactFilter filter);

// What a click on the contact list hits, where it was drawn last (shares of the picture).
struct ListHit {
    enum class Does { Filter, Up, Down, Row };
    Box box{};
    Does does = Does::Row;
    ContactFilter filter = ContactFilter::Important;  // of a filter button
    Contact contact;                                  // of a row
};

// For the names on the HUD.
struct HudWords {
    const Texts& texts;
    bool german;
};

// "850 m", "2.4 km".
std::string distance_text(float metres);

class Skirmish {
public:
    Skirmish(Install install, std::string ship, std::string loadout)
        : install_(std::move(install)),
          ship_(std::move(ship)),
          loadout_(std::move(loadout)),
          library_(std::make_shared<EffectLibrary>(install_)) {}

    // From now on the player flies this ship as it is fitted: the mounted equipment and what the hold carries. A ship
    // already in the fight is replaced at the next tick.
    void refit(const std::string& arch, std::vector<Mounted> mounted, std::map<std::string, int> hold);

    // Adds a ship with the given loadout. Throws std::runtime_error for an unknown ship or loadout.
    int add(const std::string& arch, const std::string& loadout, int side, const ShipState& state);
    // The ship picks its targets as this [Pilot] of DATA/MISSIONS does; an unknown name changes nothing.
    void set_pilot(int id, const std::string& pilot);
    // A solar that can be shot at, does not move and fires its turrets. 0 if it is not destructible.
    int add_solar(const std::string& arch, const std::string& loadout, int side, const ShipState& state);
    // A fuse burns on a ship or solar, to be seen and heard only: what it does to the ship is up to the caller.
    void burn(int id, const Fuse& fuse) { view().burn(id, fuse); }
    void carry(int id) { carried_.insert(id); }  // the ship stays when the player changes system, once
    Battle& battle();                            // for orders and questions
    void join(const Space& space);               // the player takes part from now on
    int player() const { return player_; }       // the player's id in the battle, 0 before there is one
    // What happened, for the mission; the oldest are dropped if nobody asks.
    std::vector<BattleEvent> take_events();
    GunSounds take_sounds();
    // For the music. Since the last call the player and somebody hostile have hit one another, or the player has shot
    // while the target was hostile (freelancer.exe 0x00553250, 0x005532d0).
    bool take_clash();
    // Somebody hostile is within reach of the scanner of the player's ship; never without one (0x00555240).
    bool hostile_on_scanner(const Space& space) const;

    // The autopilot attacks the nearest enemy while there is one.
    void hunt(bool on) { hunting_ = on; }
    bool fighting() const;  // the autopilot hunts and there is an enemy
    void select_enemy();    // the nearest one
    int target() const { return target_; }

    // The player is in this system now. In a new one all other ships and all shots are gone.
    void enter(const std::string& system);
    void withdraw();  // the other ships and all shots are gone
    // The fight, ships, shots, loot and reputation, written or read back.
    void io(Archive& a);

    // Before the flight's tick: takes over the controls and the trigger while fighting.
    void take_over(Space& space, Helm& helm);
    // After the flight's tick.
    void tick(Space& space, const Trigger& trigger);
    // How far out the guns should meet: at the chosen enemy, else at the end of their range.
    float aim_distance(const Space& space) const;

    bool lost() const;                 // the player's ship was destroyed
    void lower_shield(bool lowered) {  // of the player, while the cargo bay is open
        if (battle_) battle_->lower_shield(player_, lowered);
    }
    void repair();  // hull, shield and energy of the player full again
    // What is left of the player's hull, 0..1: the player state keeps it, the fight starts and goes on with it.
    float hull() const;
    void set_hull(float share);
    // What the player's ship in the fight has left of them.
    struct Kits {
        int repairs, batteries;
    };
    Kits kits() const;
    // The hold changed: the kits and batteries of the fight are the ones in it.
    void stock(const std::map<std::string, int>& hold);
    // Its keys: R chooses the nearest enemy, G takes a repair kit, F a shield battery, Q launches missiles (with Shift
    // torpedoes), E drops mines, C countermeasures. A launch goes off with the next tick.
    void press(int code, bool shift = false);
    // Loot: B has the tractor beam take hold of every crate in reach, Shift+B of the nearest one. What it brings in
    // is collected with take_pickups; `room` is what the hold can still take (units of volume), set before.
    void set_room(float room) { room_ = room; }
    std::vector<Pickup> take_pickups();
    float take_reach();                   // of the tractor beam, if it was switched on since the last call, else 0
    const LootTable& loot_table() const;  // read with the first ship
    LootField& loot() { return field_; }

    // Reputation: a ship has a faction group (found from its loadout, or named by the mission); a kill by the player
    // moves the standing with that group and with the ones that feel with it, and the groups that are hostile after it
    // shoot at the player. A new game has the standings of EXE/NewPlayer.FL.
    const FactionBook& factions();
    Reputation& reputation();
    // For the save: nullptr as long as nobody asked for it, it is the one of a new game then.
    const Reputation* known_reputation() const { return factions_ ? &reputation_ : nullptr; }
    void set_group(int ship, const std::string& group) { groups_[ship] = group; }
    // A ship of a mission keeps to what its script says about the player: no kill turns it by its faction's standing.
    void follow_script(int ship) { scripted_.insert(ship); }
    std::string group_of(int ship) const;  // "" if it has none
    Attitude attitude(int ship);           // of its group to the player, Neutral without a group

    // `hull`: of the player's ship if it is in the picture, so that its guns are too; they turn towards `aim`.
    void draw(Scene& scene, const Sector& sector, const Mat4* hull = nullptr, Vec3 aim = {});
    // All within the scanner's reach: living ships that are not wholly cloaked, the places of the system and the
    // crates; the waypoint of a job from anywhere. Enemies first, then the nearest.
    std::vector<Contact> contacts(const Space& space) const;
    void draw_hud(Painter& painter, const FlightView& view, const Space& space, const HudWords& words) const;
    // A click on the contact list: a filter button, scrolling, or a row, whose ship or place is the target then.
    // false if it hit nothing of the list.
    bool click(Point at, Space& space);
    ContactFilter filter() const { return filter_; }
    const std::vector<ListHit>& list_hits() const { return hits_; }
    const std::shared_ptr<EffectLibrary>& library() const { return library_; }
    const Battle* fight() const { return battle_.get(); }  // nullptr before there is one
    size_t effects_alive() const { return view_ ? view_->effects_alive() : 0; }

private:
    Armory& armory() const;
    BattleView& view();
    const ShipSpec* own_spec() const;  // nullptr if it cannot be read
    void ensure(const Space& space);   // the player takes part
    void hear(const std::vector<BattleEvent>& events);
    void hear_cloak(const std::string& effect, Vec3 at, const Fighter& own);
    void draw_marks(Painter& painter, const FlightView& view, const Space& space) const;
    void draw_own(Painter& painter) const;
    void add_ships(std::vector<Contact>& list, Vec3 from, float reach) const;
    void mark_ship(Painter& painter, const FlightView& view, const ShipState& own, const Contact& contact) const;
    void draw_contacts(Painter& painter, const FlightView& view, const Space& space,
                       const std::vector<Contact>& list) const;
    void draw_list(Painter& painter, const Space& space, const HudWords& words, const std::vector<Contact>& list) const;
    void draw_buttons(Painter& painter, size_t rows) const;
    std::string contact_name(const Contact& contact, const Space& space, const HudWords& words) const;
    void note_clash(const std::vector<BattleEvent>& events);
    void leave_loot(const std::vector<BattleEvent>& events);
    void judge_kills(const std::vector<BattleEvent>& events);
    void pull_loot();

    Install install_;
    std::string ship_, loadout_, system_;
    std::shared_ptr<EffectLibrary> library_;
    mutable std::unique_ptr<Armory> armory_;  // read with the first ship or shot
    std::set<int> carried_;                   // ships that go through the next change of system
    std::unique_ptr<Battle> battle_;
    std::unique_ptr<BattleView> view_;
    mutable std::unique_ptr<ShipSpec> shown_;  // of the player's ship before there is a fight
    mutable bool shown_read_ = false;
    std::vector<BattleEvent> events_;
    GunSounds sounds_;
    int player_ = 0, target_ = 0;
    bool hunting_ = false, breaking_ = false;
    bool clash_ = false;   // see take_clash
    bool fitted_ = false;  // the ship is given by mounted_ and hold_, not by the loadout
    float hull_ = 1;       // share of the player's hull for a ship that enters the fight
    std::vector<Mounted> mounted_;
    std::map<std::string, int> hold_;
    std::unique_ptr<FactionBook> factions_;
    Reputation reputation_;
    std::map<int, std::string> groups_;  // of the ships in the battle
    std::set<int> scripted_;             // see follow_script; the fleet says it again after a load
    mutable std::unique_ptr<LootTable> loot_table_;
    LootField field_;
    std::vector<Pickup> picked_;
    float room_ = 0, reached_ = 0;
    int grab_ = 0;      // 1: the nearest crate, 2: every one in reach
    Trigger launches_;  // what keys asked for since the last tick; only the launch members count
    ContactFilter filter_ = ContactFilter::Important;  // as the original starts
    mutable size_t scroll_ = 0;                        // the first row shown; drawing keeps it within the list
    mutable std::vector<ListHit> hits_;
};

}  // namespace fl
