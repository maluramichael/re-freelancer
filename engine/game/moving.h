// The moving parts of what stands in a star system: dock doors, jump gates and the rings and towers that turn all the
// time. Only for the picture: collisions and docking do not wait for a door.
#pragma once
#include <string>
#include <vector>

#include "assets/model.h"
#include "game/space.h"

namespace fl {

// A door follows what is asked of it: it opens and closes at the speed of its motion and turns round on the way.
struct Door {
    double at = 0;    // seconds into its motion, 0 is closed
    double hold = 0;  // it stays open that long after it was last asked to

    void step(bool open, double length, double seconds, double linger);
};

class MovingParts {
public:
    // Before a picture: takes the time that went by in the space since the last call.
    void update(const Space& space);
    // Of a body of the sector's scenery, by its place in the list.
    ModelPose pose(const Sector& sector, size_t index) const;

private:
    std::string system_;
    double time_ = 0;
    std::vector<int> things_;  // by body: the thing of the sector, -1 for none
    std::vector<Door> doors_;  // by body
};

}  // namespace fl
