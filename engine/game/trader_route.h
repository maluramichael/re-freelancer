// Where the traders of the random population go: out of one dock of the system to another, through a trade lane where
// that is faster (docs/original-population.md, section 5). Pure choices, game/population.h acts on them.
#pragma once
#include <optional>
#include <vector>

#include "data/loot.h"
#include "data/mission.h"
#include "game/sector.h"

namespace fl {

struct TradeRequest {
    Vec3 player;
    float least = 0, most = 0;  // metres from the player where the wing may appear
    float clear = 0;            // and from every thing
};

struct TradeRun {
    int goal = -1;  // the thing of the sector to dock at in the end
    Vec3 start;     // outside the first dock
};

// Two bases of the sector with a way between them that leads through no planet and no sun. Nothing if there is none.
std::optional<TradeRun> choose_trade(const Sector& sector, const TradeRequest& request, Dice& dice);

// The docking orders from there to the goal: the ring of a lane first if that is faster.
std::vector<MissionOrder> trade_orders(const Sector& sector, Vec3 from, int goal);

}  // namespace fl
