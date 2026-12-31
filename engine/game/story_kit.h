// The ships of the way through the story, and what a player has who begins at one of its missions (-mission, for
// testers): the ship, the guns and about the money with which the test pilot of docs/durchspielen.md comes there.
#pragma once
#include <string>

#include "data/dealer.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/save.h"

namespace fl {

// A ship with one kind of gun on every free weapon hardpoint.
struct Outfit {
    const char* package;
    const char* gun;
    const char* thruster;  // "" for none
};
// The first ship worth its money, sold on the Battleship Missouri, where mission 3 begins.
constexpr Outfit kDefender = {"le_package", "li_gun02_mark03", ""};
// A heavy fighter for the missions 8 to 10, everything of it from the dealers on Kyushu. About 121,000 credits.
constexpr Outfit kHawk = {"bhe_package", "ku_gun01_mark01", "ge_s_thruster_03"};
// For the rest of the story: the Osiris sells it from level 16 for 1000 credits, and the gun from the same level.
// Without a thruster: with one the combat autopilot runs in among the nomads of mission 12 and dies there.
constexpr Outfit kAnubis = {"oe_package", "fc_or_gun02_mark02", ""};

// The player in that ship, with full stocks of repair kits and shield batteries. Money and standings stay. Throws
// std::runtime_error if the game has no such ship.
PlayerState with_outfit(PlayerState player, const Catalog& catalog, const Outfit& outfit);

// The name of a story mission as the game writes it, in whatever case it was typed. Throws std::runtime_error with the
// valid names for one that is none.
std::string story_mission(const std::string& name);

// What a won mission makes of the standings: all its SetRep lines, read as Story reads them. The triggers stand in the
// files in the order of the plot, so the last line for a faction is the one that lasts.
void mission_standings(PlayerState& player, const Mission& mission);

// The player at the start of that mission; `player` is that of a new game, with its standings. The missions before it
// are done and have left their mark on the standings: Liberty hunts the player after mission 4, Kusari after 8. Throws
// std::runtime_error for a name that is no story mission.
PlayerState story_kit(const Install& install, PlayerState player, const Catalog& catalog, const std::string& mission);

}  // namespace fl
