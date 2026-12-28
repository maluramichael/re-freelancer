// How a ship gets to its place in a formation when something solid lies between. The original flies an order to go to
// the leader first and holds the place from then on (common.dll 0x062cb700: from further than 200 m, to a leader
// slower than 10 m/s). Ours goes round whatever is in the way for every leader, the ways are our own.
#pragma once
#include <optional>
#include <vector>

#include "game/sector.h"

namespace fl {

class FormationWay {
public:
    // Once per tick: where to fly to before the place, nothing if the way to it is free or none was found.
    std::optional<Vec3> next(const Sector& sector, Vec3 ship, Vec3 place);
    void forget();

private:
    void look(const Sector& sector, Vec3 ship, Vec3 place);

    std::vector<Vec3> way_;  // the next point last
    Vec3 planned_for_;       // where the place was then
    int wait_ = 0;           // ticks until the next look
};

}  // namespace fl
