// Names and descriptions of everything in the game, by the numbers the INI files use (ids_name, ids_info).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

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

// One line of an infocard, with what its <TRA> and <JUST> say about it.
struct CardLine {
    std::string text;  // "" for an empty line
    bool bold = false, large = false, centered = false;
};

// The lines of an infocard, one for every <PARA/>.
std::vector<CardLine> card_lines(const std::string& xml);

// Reads EXE/resources.dll and the DLLs of [Resources]; a number is (position of the DLL << 16) | number inside it.
// A DLL that is not there is left out, the log of the installation names it.
Texts load_texts(const Install& install);

}  // namespace fl
