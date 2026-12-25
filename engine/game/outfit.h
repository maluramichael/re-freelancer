// The rules of the dealers without a screen: buying and selling equipment, mounting it on the hardpoints of the
// player's ship, and buying a ship with the old one taken in part payment. Every function either does all of what was
// asked or changes nothing (a purchase of several pieces buys as many as money, hold and limits allow).
#pragma once
#include <string>
#include <vector>

#include "data/dealer.h"
#include "data/save.h"
#include "game/trade.h"

namespace fl {

enum class Refusal {
    None,
    Unknown,    // not in the list, or the base does not deal in it
    Money,      // too little money
    Rank,       // the player's rank is too low for it
    Room,       // the hold is too small
    Limit,      // the ship carries no more of these kits
    Hardpoint,  // the ship has no such hardpoint
    Type,       // the hardpoint does not take this kind of equipment
    Missing,    // it is not in the hold, or there is nothing to take off
};

// The level the dealers' lists ask for: the rank of the save. The guides' levels (mission 9 at level 16) are the ranks
// the original counts up to at that point.
int player_level(const PlayerState& player);

// Our own wording.
std::string refusal_text(Refusal refusal, bool german);

// What the repair of the hull costs: the damage times the ship's hit points times 0.33, cut off, at least 1, 0 for a
// whole ship (freelancer.exe 0x004b39b0; 0.33 is the ship_repair_cost of a base, common.dll 0x06264980, which no base
// file of the game changes).
int repair_price(const PlayerState& player, const Catalog& catalog);
// Pays it and makes the hull whole.
Refusal repair_hull(PlayerState& player, const Catalog& catalog);

// Into the hold; the missiles that come with a launcher come too.
Refusal buy_gear(PlayerState& player, const Catalog& catalog, const std::vector<GearOffer>& offers, const Deal& deal);
// Out of the hold. Every base takes everything, at its own price or else the plain one of the good. A piece owned
// before the visit brings 0.3 of it (freelancer.exe 0x0047eea0); one bought during the visit (`fresh` of them), and
// whatever stacks, brings the full price.
Refusal sell_gear(PlayerState& player, const Catalog& catalog, const std::vector<GearOffer>& offers, const Deal& deal);
// What a dealer pays for one piece the player has owned.
int used_price(const Gear& piece);

// From the hold onto a hardpoint ("" for the inside of the ship: it takes the place of the piece of that kind). What
// was there goes to the hold.
Refusal mount_gear(PlayerState& player, const Catalog& catalog, const Deal& item, const std::string& hardpoint);
// To the hold.
Refusal unmount_gear(PlayerState& player, const std::string& hardpoint);
// Where a piece of the hold would go: the first free hardpoint that takes it, else the first that takes it.
// false if none does.
bool place_for(const PlayerState& player, const Catalog& catalog, const std::string& item, std::string& hardpoint);

// What the dealer pays for the ship as it is (freelancer.exe 0x004c6e90, 0x004c6f70): 0.8 of the hull's price and the
// used price of what is mounted. The hull's part shrinks with the damage.
int ship_worth(const PlayerState& player, const Catalog& catalog);
// What the story counts before it goes on (server.dll 0x06d552d0): the money, 0.8 of the hull's price, 0.3 of that of
// a piece of equipment, mounted or not, and the full price of what stacks (assumed: that flag of the good is the
// `combinable` of goods.ini).
int player_worth(const PlayerState& player, const Catalog& catalog);
// The rank this worth stands for in free play, 0 below the first step of the table.
int rank_for_worth(const Catalog& catalog, int worth);
// The package of the list replaces the player's ship; the old one's worth goes against the price, the hold stays.
// Repair kits and shield batteries the new ship has no room for are sold.
Refusal buy_ship(PlayerState& player, const Catalog& catalog, const std::vector<ShipOffer>& offers,
                 const std::string& package);

}  // namespace fl
