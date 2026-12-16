// Names and descriptions of everything in the game, by the numbers the INI files use (ids_name, ids_info).
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "data/install.h"

namespace fl {

struct Texts {
    std::map<std::uint32_t, std::string> names;
    std::map<std::uint32_t, std::string> infocards;

    // "" if the number has no name.
    std::string name(std::uint32_t id) const;
    // The words of an infocard without its markup, "" if there is none of that number.
    std::string card(std::uint32_t id) const;
};

// What the <TEXT> elements of an infocard hold, a blank between them.
std::string plain_words(const std::string& xml);

// Reads EXE/resources.dll and the DLLs of [Resources]; a number is (position of the DLL << 16) | number inside it.
Texts load_texts(const Install& install);

}  // namespace fl
