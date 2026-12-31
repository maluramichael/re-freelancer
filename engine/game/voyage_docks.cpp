// The voyage's part in docking: which bases would not have the player just now. The original refuses at the same
// attitude as it attacks on sight (content.dll 0x06f6c920). Only what has a base behind it: gates, holes and lanes
// stay open to everybody.
#include <set>

#include "core/text.h"
#include "game/voyage.h"

namespace fl {
namespace {

constexpr double kLookAgain = 1;  // seconds between two looks at the standings

}  // namespace

// ponytail: nobody is turned away during a mission of the story, it must not lock the player out of itself.
void Voyage::refuse_docks() {
    const std::string& system = space_.sector().system;
    if (story_) {
        space_.refuse_docks({});
        docks_system_.clear();
        return;
    }
    if (same_name(system, docks_system_) && space_.time() < docks_due_) return;
    docks_system_ = system;
    docks_due_ = space_.time() + kLookAgain;
    std::set<std::string> refused;
    for (const Thing& thing : space_.sector().things) {
        const SystemObject& object = thing.object;
        if (!object.dock_with.empty() && !object.faction.empty() &&
            skirmish_.reputation().attitude(object.faction) == Attitude::Hostile)
            refused.insert(lower(object.nickname));
    }
    space_.refuse_docks(std::move(refused));
}

}  // namespace fl
