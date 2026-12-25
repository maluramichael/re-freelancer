// The fuses of DATA/FX/fuse*.ini: what burns, bursts and breaks off, and when, once a ship or a solar goes up.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "core/math.h"
#include "data/install.h"

namespace fl {

// A [start_effect].
struct FuseEffect {
    double at = 0;  // seconds after the fuse was lit
    std::string effect, hardpoint;
    Mat4 offset;            // from the hardpoint
    bool attached = false;  // moves with the ship
};

// A [destroy_group]: a part of the model that is gone from then on.
struct FuseBreak {
    double at = 0;
    std::string part;  // lower case
};

struct Fuse {
    double lifetime = 0;
    bool death = false;  // the ship is gone at its end
    // With those of the fuses it ignites, in the order of time.
    std::vector<FuseEffect> effects;
    std::vector<FuseBreak> breaks;
};

using Fuses = std::map<std::string, Fuse>;  // by lower-case name

// Those of the files Freelancer.ini lists.
Fuses load_fuses(const Install& install);

}  // namespace fl
