// The rooms of a base: its INI files name a set scene, ambient scenes, a camera and the places to click
// (docs/formate.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/universe.h"

namespace fl {

// The template by which rooms and scenes name the ship the player flies, lower case.
constexpr const char* kPlayerShip = "playership";
// An effect scenes name for the engines of that ship. The original never plays the particles of this name.
constexpr const char* kPlayerShipEngines = "playershipengines";

struct Hotspot {
    std::string label;     // the IDS_ name of the button
    std::string behavior;  // "ExitDoor", "VirtualRoom", "Repair", "NewsVendor" ...
    std::string room;      // where an ExitDoor leads; of a VirtualRoom the counter ("Trader") that stands in this room
    std::string counter;   // set_virtual_room: the counter in that room to which an ExitDoor leads at once
};

struct Room {
    std::string nickname;
    std::string set_script;            // the room itself, relative to DATA
    std::vector<std::string> ambient;  // scripts with light and fog
    std::vector<std::string> traffic;  // "TRAFFIC_PRIORITY": ships that pass by, only their light is taken
    std::string entrance;              // "goodscart_script": played as the player comes in, "" for none
    std::string camera;                // name of a camera in the set
    std::string ship_place;            // the marker of the set on which the player's ship stands, "" for none
    std::string landing, launching;    // scripts in which that ship comes down on its place and takes off, "" for none
    std::vector<Hotspot> hotspots;
    std::string music, ambience;                     // nicknames of the sounds of the room, "" for none
    bool music_once = false, ambience_once = false;  // "oneshot": played once, not over and over
    std::string animation;                           // the motion of the set that runs all the time, lower case
};

struct BaseRooms {
    std::string start;  // nickname of the room one lands in
    std::vector<Room> rooms;

    // By nickname, ignoring case. nullptr if there is none.
    const Room* room(const std::string& nickname) const;
};

// Throws std::runtime_error for an unknown base.
BaseRooms load_base_rooms(const Install& install, const std::string& base);
// Which model a scene means by a template name: DATA/PetalDB.ini, and for the ships and goods a dealer shows
// Ships/rtc_shiparch.ini and Equipment/prop_equip.ini, those with their material libraries. By lower-case name, paths
// relative to DATA. kPlayerShip is left out: its entry is a placeholder.
std::map<std::string, Archetype> load_templates(const Install& install);

}  // namespace fl
