// Who is at a fixed place of a room: mbases.ini names the character, the marker of the set and the script of the
// motions; bodyparts.ini says which files a character is made of.
#pragma once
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

// The files the motions are in: [Animations] of bodyparts.ini.
std::vector<std::string> motion_files(const Install& install);

}  // namespace fl
