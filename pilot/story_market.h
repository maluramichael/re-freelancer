// What the player of the whole run (tests/test_playthrough.cpp) does between two missions: trade for money, buy a
// better ship and its guns. All of it with the keys of the dealers' lists and with flights through the gates.
#pragma once
#include <string>
#include <vector>

#include "data/dealer.h"
#include "game/story_kit.h"
#include "story_pilot.h"

namespace fltest {

// A ware that is cheap at one base and dear at another.
struct TradeRoute {
    const char* ware;
    const char* from;
    const char* to;
};
// New Tokyo to a base one gate away. About 490 credits a unit, the best way that only leads through gates.
constexpr TradeRoute kSidearms = {"commodity_sidearms", "Ku01_01_base", "Ku05_01_base"};

struct Errand {
    fl::Outfit outfit;
    TradeRoute route;
    const char* shop;  // the base that sells ship and gear
};

// Buys the outfit piece by piece, the ship as soon as there is money for it, and trades for what is missing. The
// pilot's plans are other ones afterwards. false if something did not work out (it is printed).
bool earn(Autopilot& pilot, const fl::Install& install, const fl::Catalog& catalog, const Errand& errand);

// The same at the base one stands on, with the money one has: hardpoints may stay empty. false without the ship.
bool change_ship(Autopilot& pilot, const fl::Catalog& catalog, const fl::Outfit& outfit);
// At the equipment dealer: repair kits and shield batteries up to what the ship carries, or the money reaches. A
// thrifty pilot only tops up a few repair kits: a side job pays less than a full load costs.
void restock(Autopilot& pilot);

}  // namespace fltest
