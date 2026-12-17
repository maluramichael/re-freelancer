// Loot in space: the crates a destroyed ship leaves, drifting, and the tractor beam that pulls them to the player's
// ship. What drops is data/loot.h's business; this is the world part. No window, no game data needed.
#pragma once
#include <string>
#include <vector>

#include "core/math.h"
#include "data/loot.h"

namespace fl {

struct Crate {
    int id = 0;
    std::string item;  // lower-case nickname
    int count = 1;
    Vec3 position, velocity;
    double age = 0;
    bool pulled = false;  // the tractor beam has it
};

struct Pickup {
    std::string item;
    int count = 0;
};

class LootField {
public:
    // Returns the crate's id. Missions spawn their loot (MsnLoot) the same way.
    int spawn(const std::string& item, int count, Vec3 position, Vec3 velocity);
    // The crates a wreck leaves, thrown a few metres from where it was and adrift with a share of its speed.
    void leave(const std::vector<Drop>& drops, Vec3 position, Vec3 velocity, Dice& dice);

    // The tractor beam takes hold: the nearest crate within `range` of `ship` (the rest too if `all`) that fits into
    // `room` units of the hold. Returns how many it took hold of.
    int tractor(const LootTable& table, Vec3 ship, float range, bool all, float room);

    // One tick: crates drift or are pulled, a crate within `reach` of the ship is picked up, an old one is gone.
    // `range` is how far the beam holds on to a crate.
    std::vector<Pickup> step(Vec3 ship, float reach, float range);

    void clear() { crates_.clear(); }
    const std::vector<Crate>& crates() const { return crates_; }

private:
    std::vector<Crate> crates_;
    int next_ = 1;
};

}  // namespace fl
