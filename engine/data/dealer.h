// What the equipment dealer and the ship dealer of a base have: every piece of equipment and every ship package of the
// game with its price, what a ship's hardpoints take, and the goods a base lists in market_misc.ini and
// market_ships.ini (docs/formate.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/loadout.h"
#include "data/texts.h"

namespace fl {

// A piece of equipment or a commodity: everything the game lists in an equipment file with a nickname.
struct Gear {
    std::string nickname;  // lower case
    std::string name;
    std::string kind;       // the section it is read from, lower case: "gun", "shieldgenerator", "engine", "commodity"
    std::string fits;       // the hardpoint type it needs ("hp_gun_special_1"); "" if there is none
    bool inside = false;    // mounts without a hardpoint, one of each kind: engine, power plant, scanner, tractor
    int price = 0;          // of one piece, 0 if no good sells it
    float volume = 0;       // of one piece in the hold
    std::string free_ammo;  // comes with it for nothing: a launcher's missiles
    int free_count = 0;
    bool stacks = false;  // the good is `combinable`: wares, ammunition, kits

    // A gun, shield, thruster or the like: it can be mounted on this kind of ship at all.
    bool mountable() const { return inside || !fits.empty(); }
};

// A hardpoint of a ship that takes what a player buys, and the types it takes.
struct Slot {
    std::string hardpoint;  // lower case
    std::vector<std::string> accepts;
};

struct Hull {
    std::string ship;  // shiparch nickname, lower case
    std::string name;
    int price = 0;  // of the bare hull
    int hold = 0;
    int ship_class = 0;
    int repair_limit = 0, battery_limit = 0;  // how many repair kits and shield batteries it carries, 0: no limit
    std::vector<Slot> slots;
    float hit_points = 0;  // of the bare ship: what a repair is paid by
};

// A ship as the dealer sells it: hull and the equipment it comes with.
struct Package {
    std::string nickname;  // lower case
    std::string ship;
    std::vector<Mounted> fittings;
    std::map<std::string, int> hold;  // what comes in the hold: kits, ammunition
};

struct Catalog {
    std::map<std::string, Gear> gear;
    std::map<std::string, Hull> hulls;  // by ship nickname
    std::map<std::string, Package> packages;
    std::vector<std::pair<int, int>> ranks;  // PTough.ini: from this worth on this rank, rising

    const Gear* find(const std::string& nickname) const;
    const Hull* hull(const std::string& ship) const;
    // Hull and what comes with it, as the dealer prices it (assumed: the sum of the prices of the parts).
    int package_price(const Package& package) const;
    // The room all that is in the hold takes, commodities included.
    float hold_volume(const std::map<std::string, int>& hold) const;
};

// What a base lists. `sold`: it sells, otherwise it only buys.
struct GearOffer {
    std::string nickname;  // lower case
    int price = 0;
    int rank = 0;  // the player's rank from which it is shown
    float reputation = -1;
    bool sold = true;
};

struct ShipOffer {
    std::string package;  // lower case
    int price = 0;
    int rank = 0;
    float reputation = -1;
    bool sold = true;
};

// Throws std::runtime_error if a listed file cannot be read.
Catalog load_catalog(const Install& install, const Texts& texts);
// In the order of the file; empty for a base that has no list.
std::vector<GearOffer> load_gear_offers(const Install& install, const Catalog& catalog, const std::string& base);
std::vector<ShipOffer> load_ship_offers(const Install& install, const Catalog& catalog, const std::string& base);
// What a loadout of the loadout files mounts (not what it carries in the hold), in the order of the file. Throws
// std::runtime_error if there is no such loadout.
std::vector<Mounted> load_mounted(const Install& install, const std::string& loadout);

}  // namespace fl
