// The star systems: DATA/UNIVERSE names them, each system file places its objects, solararch says what they look like.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/math.h"
#include "data/install.h"

namespace fl {

struct SystemObject {
    std::string nickname;
    std::string archetype;  // lower case
    Vec3 position;
    Vec3 rotation;  // degrees around x, y, z
    std::uint32_t name = 0;
};

struct StarSystem {
    std::string nickname;
    std::uint32_t name = 0;
    std::vector<SystemObject> objects;
};

struct Archetype {
    std::string type;                    // for example "PLANET" or "STATION"
    std::string model;                   // as written, relative to DATA
    std::vector<std::string> materials;  // as written, relative to DATA
};

// All systems of the universe file, without their objects.
std::vector<StarSystem> list_systems(const Install& install);
// Throws std::runtime_error for an unknown system.
StarSystem load_system(const Install& install, const std::string& nickname);
// By lower-case nickname.
std::map<std::string, Archetype> load_archetypes(const Install& install);

}  // namespace fl
