// One star system as a place to fly in: where things are, what they are made of and where to dock.
#pragma once
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "assets/solid.h"
#include "core/math.h"
#include "data/fields.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/universe.h"

namespace fl {

constexpr float kShipRadius = 12;  // ponytail: the ship collides as a ball, its own hull when fights need it
constexpr const char* kWaypoint = "WAYPOINT";  // nickname and type of the place a job leads to

struct Thing {
    SystemObject object;
    std::string type;  // of the archetype: "PLANET", "STATION", "TRADELANE_RING" ...
    Mat4 world;
    float radius = 0;                            // around the position
    const std::vector<Solid>* solids = nullptr;  // in model space; nullptr: a ball of `radius` if it is solid at all
    bool dockable = false;
    Vec3 mount;    // where docking ends, world space
    Vec3 outward;  // unit vector from the mount to where ships come from
    float mount_radius = 0;
    bool added = false;  // a mission put it in; it has no name of its own and is targeted all the same
    // Where launched ships come out and to where: a docking ring has a second gate for that.
    Vec3 launch_mount, launch_way;
    // Where the cameras stand that watch a ship dock and being launched, world space; not every model has them.
    std::optional<Vec3> dock_camera, launch_camera;
    bool flies_on = false;      // a docked ship flies on through it before the base is there: the docking rings
    std::optional<Vec3> level;  // where the nose points while the ship rises into the bay of a battleship
};

// One kind of asteroid: what it looks like, and as a thing what it is hit by (its place is set per rock).
struct RockKind {
    const Asset* asset = nullptr;
    Thing thing;
};

struct Sector {
    std::string system;
    std::uint32_t name = 0;  // of the system, as a number of the texts
    Scenery scenery;         // for drawing
    std::vector<Thing> things;
    std::map<std::string, std::unique_ptr<std::vector<Solid>>> solids;  // by archetype

    // -1 if there is none; names compare without case.
    Fields fields;
    std::map<std::string, RockKind> rock_kinds;  // by archetype

    int find(const std::string& nickname) const;
    int find_base(const std::string& base) const;  // the thing to dock at for this base
};

Sector load_sector(const Install& install, const std::string& system);

// A thing the mission makes after the sector was loaded, to dock at (the Osiris). It has a place and a dock but no
// model to draw or to collide with. Does nothing if the archetype is not known.
void add_dock(Sector& sector, const Install& install, const SystemObject& object);

// Whether no thing comes closer than `margin` to the place.
bool clear_of_things(const Sector& sector, Vec3 at, float margin);

// Pushes a ball out of the thing. true if it touched; `position` and `velocity` are then corrected.
bool collide(const Thing& thing, float ball, Vec3& position, Vec3& velocity);

}  // namespace fl
