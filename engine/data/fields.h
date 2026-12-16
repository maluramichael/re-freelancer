// Asteroid fields and nebulae of a star system: the zones they fill, the cube of rocks a field repeats around the
// ship and the fog of a nebula (docs/formate.md).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/math.h"
#include "data/install.h"
#include "data/universe.h"

namespace fl {

struct Zone {
    enum class Shape { Sphere, Ellipsoid, Box, Cylinder };
    Shape shape = Shape::Sphere;
    Vec3 position;
    Mat4 turn;
    Vec3 size;  // radii; box: full sides; cylinder: radius and height

    // How far out a point is: 0 in the middle, 1 at the rim, more outside.
    float depth(Vec3 point) const;
};

// A zone with the zones cut out of it.
struct Region {
    Zone zone;
    std::vector<Zone> exclusions;
    bool holds(Vec3 point) const;
};

struct Rock {
    std::string archetype;  // lower case
    Vec3 offset;            // from the middle of the cube, in half cubes
    Vec3 rotation;          // degrees
};

struct AsteroidField {
    Region region;
    float cube = 0;   // edge of the cube
    float fill = 0;   // how far around the ship cubes are filled
    float empty = 0;  // share of the cubes that stay empty
    std::vector<Rock> rocks;
};

struct Nebula {
    Region region;
    float fog_near = 0, fog_far = 0;
    std::uint32_t color = 0xFF000000u;
};

struct Fields {
    std::vector<AsteroidField> asteroids;
    std::vector<Nebula> nebulae;
};

Fields load_fields(const Install& install, const std::string& system);
// What a rock of a field looks like, by lower-case nickname.
std::map<std::string, Archetype> load_rock_archetypes(const Install& install);

}  // namespace fl
