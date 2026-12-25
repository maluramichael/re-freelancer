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

// Where the tractor beam holds on: the ship, how far it reaches and the room left in the hold (units of volume).
struct Reach {
    Vec3 ship;
    float range = 0;
    float room = 0;
};
enum class Grab { Nearest, All };

class Archive;

class LootField {
public:
    // Returns the crate's id. Missions spawn their loot (MsnLoot) the same way.
    int spawn(const std::string& item, int count, Vec3 position, Vec3 velocity);
    // The crates a wreck leaves, thrown a few metres from where it was and adrift with a share of its speed.
    void leave(const std::vector<Drop>& drops, Vec3 position, Vec3 velocity, Dice& dice);

    // The tractor beam takes hold: the nearest crate within reach (the rest too for Grab::All) that fits into the
    // room of the hold. Returns how many it took hold of.
    int tractor(const LootTable& table, Reach reach, Grab grab);

    // One tick: crates drift or are pulled, a crate within `reach` of the ship is picked up, an old one is gone.
    // `range` is how far the beam holds on to a crate.
    std::vector<Pickup> step(Vec3 ship, float reach, float range);

    void remove(int id);
    void clear() { crates_.clear(); }
    void io(Archive& a);
    const std::vector<Crate>& crates() const { return crates_; }
    const Crate* find(int id) const {  // nullptr if it is gone
        for (const Crate& crate : crates_)
            if (crate.id == id) return &crate;
        return nullptr;
    }

private:
    std::vector<Crate> crates_;
    int next_ = 1;
};

}  // namespace fl
