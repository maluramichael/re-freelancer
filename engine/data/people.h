// Who is at a fixed place of a room: mbases.ini names the character, the marker of the set and the script of the
// motions; bodyparts.ini says which files a character is made of.
#pragma once
#include <cstdint>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "core/math.h"
#include "data/install.h"

namespace fl {

struct Person {
    std::string body, head, left, right;  // full paths of the .dfm files, "" if the game has none
    std::string marker;                   // where in the set scene
    std::string script;                   // full path of the .thn with the motions
};

// The fixtures of a room of a base; none for a base mbases.ini does not know.
std::vector<Person> load_fixtures(const Install& install, const std::string& base, const std::string& room);

// Somebody of a scene script by the name of their template: [Costume] of costumes.ini. Without a body if it has none.
Person load_costume(const Install& install, const std::string& name);

// Somebody one can talk to in the bar, as numbers of the texts in the resource DLLs.
struct Patron {
    std::uint32_t name = 0;
    std::uint32_t rumor = 0;  // what they tell somebody at the start of the story, 0 for nothing
};

// Somebody who may stand or sit about in a room of a base. The marker and the script are empty until they have a place.
struct Guest {
    Person person;
    Patron patron;
    bool female = false;
};

// Who may come into a room, as content.dll picks them (docs/original.md).
struct Crowd {
    int seats = 0;  // "character_density" of the room less its fixtures
    // [BaseFaction] of the base: its weight and those of its people who may be in this room.
    std::vector<std::pair<float, std::vector<Guest>>> factions;
    // The scripts of genericScripts.ini that move somebody who only waits, by sex and posture ("stand", "sitlow").
    std::map<std::pair<bool, std::string>, std::vector<std::string>> idles;
};

// Empty for a base mbases.ini does not know.
Crowd load_crowd(const Install& install, const std::string& base, const std::string& room);

// The guests of one visit: a faction by its weight, one of its people, one of the free places for guests
// (Zg/NPC/m*/*/A/posture, names in lower case) each, until the room is full.
std::vector<Guest> seat_guests(Crowd crowd, const std::map<std::string, Mat4>& markers, std::mt19937& random);

// The files the motions are in: [Animations] of bodyparts.ini.
std::vector<std::string> motion_files(const Install& install);

}  // namespace fl
