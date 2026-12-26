// The teleporter of the F10 menu, for testers: where one can jump to, as the data of the game lists it, and the ship
// one has afterwards. The original has nothing of the kind. FrontEnd shows it only with [testing] cheats = 1.
#pragma once
#include <string>
#include <vector>

#include "data/install.h"
#include "data/save.h"
#include "game/dealer.h"

namespace fl {

// The story missions, in the order the game plays them: every DATA/MISSIONS/M*/M*.ini.
std::vector<std::string> teleport_missions(const Install& install);
// The bases one can stand on in that system: those an object of the system docks with, in the order of the file.
std::vector<std::string> teleport_bases(const Install& install, const std::string& system);

// What the player has after a jump.
enum class Kit { Carried, Fresh, All };

// "Everything": the dearest ship package, on every hardpoint the dearest piece that fits, ammunition, repair kits and
// shield batteries to the limit, money and the highest rank.
PlayerState full_kit(PlayerState player, const Catalog& catalog);

}  // namespace fl
