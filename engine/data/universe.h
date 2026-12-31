// The star systems: DATA/UNIVERSE names them, each system file places its objects, solararch says what they look like.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/math.h"
#include "data/install.h"
#include "data/texts.h"

namespace fl {

struct SystemObject {
    std::string nickname;
    std::string archetype;  // lower case
    Vec3 position;
    Vec3 rotation;  // degrees around x, y, z
    std::uint32_t name = 0;
    float atmosphere = 0;  // atmosphere_range of planets and suns
    // What can be done there; names as written, "" if not.
    std::string dock_with;                 // the base behind a docking ring or a station
    std::string faction;                   // whose it is: the key `reputation` (content.dll 0x06ed5590)
    std::string parent;                    // the object this is a part of (station modules), "" if none
    std::string goto_system, goto_object;  // where a jump gate or hole leads
    std::string goto_tunnel, jump_effect;  // its [gate_tunnel] and [JumpGateEffect], lower case
    std::string prev_ring, next_ring;      // the chain of a trade lane
    std::string loadout;                   // lower case, "" for the one of the archetype
};

struct StarSystem {
    std::string nickname;
    std::uint32_t name = 0;
    std::vector<SystemObject> objects;
};

// A place of a model to dock at: "ring", "berth", "jump", "moor_medium" ...
struct DockPoint {
    std::string kind;
    std::string hardpoint;
    float radius = 0;
    std::string opens;  // the motion that opens its door, "" if it has none
};

struct Archetype {
    std::string type;                    // for example "PLANET" or "STATION"
    std::string model;                   // as written, relative to DATA
    std::vector<std::string> materials;  // as written, relative to DATA
    float solar_radius = 0;
    std::vector<DockPoint> docks;
    bool docking_camera = true;  // off: the base is there as soon as the dock is reached (freelancer.exe 0x00542da0)
    std::string opens;           // the motion of a jump gate
    std::string loadout;         // lower case
    std::vector<float> lod_ranges;
};

// A place with rooms; the thing to dock at is the object of its system that names it in dock_with.
struct Base {
    std::string system;
    std::uint32_t name = 0;
};

// What the player reads for a base: its name of the data, else the nickname.
std::string base_title(const std::map<std::string, Base>& bases, const Texts& texts, const std::string& base);

// The path of a file that Freelancer.ini names under this key. Throws std::runtime_error if it names none.
std::string data_file(const Install& install, const char* key);
// The turn of an object or zone of a system from its "rotate" degrees.
Mat4 turned(Vec3 degrees);
// The sections of a system's own file. Throws std::runtime_error for an unknown system.
std::vector<IniSection> read_system(const Install& install, const std::string& nickname);
// By lower-case nickname.
std::map<std::string, Base> load_bases(const Install& install);
// All systems of the universe file, without their objects.
std::vector<StarSystem> list_systems(const Install& install);
// Throws std::runtime_error for an unknown system.
StarSystem load_system(const Install& install, const std::string& nickname);
// By lower-case nickname.
std::map<std::string, Archetype> load_archetypes(const Install& install);

}  // namespace fl
