// Who is at a fixed place of a room: mbases.ini names the character, the marker of the set and the script of the
// motions; bodyparts.ini says which files a character is made of.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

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
    std::uint32_t rumor = 0;  // what they tell somebody at the start of the story
};

// The people of the bar of a base who have something to tell.
std::vector<Patron> load_patrons(const Install& install, const std::string& base);

// The files the motions are in: [Animations] of bodyparts.ini.
std::vector<std::string> motion_files(const Install& install);

}  // namespace fl
