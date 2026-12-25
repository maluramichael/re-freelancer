// What a destroyed ship leaves behind, from DATA/MISSIONS/LootProps.ini and the equipment files Freelancer.ini lists:
// which items can drop, with what chance and how many, how the crate looks and how much room an item takes. The rules
// are plain data and a pure function of a dice; docs/formate.md says what the files give and what is assumed.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"

namespace fl {

// [mLootProps] drop_properties = percent, a, b, c, most, fewest. The meaning of a, b and c is not known (a and b are
// numbers of PTough.ini's scale, c is 0 or 1); percent and the counts are assumed from the values.
struct LootRule {
    float percent = 0;
    int most = 1, fewest = 1;
};

// [PhantomLoot]: loot a ship drops although it carries nothing, by the difficulty level of its pilot.
struct PhantomRule {
    std::string item;  // lower case
    int level_low = 0, level_high = 0;
    float percent = 0;
    int fewest = 1, most = 1;
};

enum class ItemKind { Commodity, Equipment, RepairKit, ShieldBattery, Ammunition };

struct LootCrate {
    std::string model;     // resolved path of the .3db
    std::string material;  // resolved path of its material library, "" if it has none
    std::vector<float> lod_ranges;
};

struct LootTable {
    std::map<std::string, LootRule> rules;  // by lower-case nickname of the item
    std::vector<PhantomRule> phantoms;
    std::set<std::string> lootable;              // equipment with lootable = true
    std::map<std::string, ItemKind> kinds;       // of every item the equipment files name
    std::map<std::string, float> volumes;        // the room one unit takes in the hold
    std::map<std::string, std::uint32_t> names;  // the text number of its name
    std::map<std::string, std::string> look;     // item to the nickname of its crate (loot_appearance)
    std::map<std::string, LootCrate> crates;     // by nickname

    ItemKind kind(const std::string& item) const;
    float volume(const std::string& item) const;
    const LootCrate* crate_of(const std::string& item) const;  // nullptr if it has none
};

// Throws std::runtime_error if a listed file cannot be read.
LootTable load_loot_table(const Install& install);

// The difficulty level ("d11") of every NPCShipArch of DATA/MISSIONS/npcships.ini, by lower-case loadout nickname.
std::map<std::string, int> load_pilot_levels(const Install& install);

// Numbers that repeat for a given seed.
class Dice {
public:
    explicit Dice(std::uint32_t seed = 1) : state_(seed ? seed : 1) {}
    float next();               // 0 up to but not including 1
    int between(int a, int b);  // a and b included, in either order

private:
    std::uint32_t state_;
};

struct Drop {
    std::string item;
    int count = 0;
};

// What a ship carries: its cargo and its fitted equipment, by lower-case nickname.
struct Carried {
    std::string item;
    int count = 1;
};

// What a destroyed ship leaves: every lootable item it carries by its rule (never more than it carried), and the
// phantom loot of its level. Merged by item, in the order of first appearance.
std::vector<Drop> roll_drops(const LootTable& table, const std::vector<Carried>& carried, int level, Dice& dice);

// Puts `count` of `item` into the hold as far as the room goes (`hold` is its size, units of volume); returns how many
// went in. What says volume 0 in its file takes no room.
struct Stowage {
    std::map<std::string, int>& cargo;
    int hold;
};
// Of one kind of ammunition (missiles, mines, countermeasures) a ship carries no more (common.dll MAX_PLAYER_AMMO,
// 0x063ed1d4; no data file changes it).
constexpr int kMostAmmo = 50;
int stow(Stowage stowage, const LootTable& table, const std::string& item, int count);

// The room the cargo takes.
float cargo_volume(const std::map<std::string, int>& cargo, const LootTable& table);

}  // namespace fl
