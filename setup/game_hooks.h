// What the setup does only for Freelancer: finding the player's game and telling the program where it is.
#pragma once
#include <string>
#include <vector>

#include "installer.h"

namespace fl::setup {

inline constexpr char kIniName[] = "freelancer.ini";
inline constexpr char kGameValue[] = "GameDir";  // in our Apps entry

// Where the game probably is: the last installation, the entry of the original setup, its default folder. In UTF-8.
std::vector<std::string> likely_game_folders(const Places& places);

// The only thing the program needs to know from the setup. Other settings in the file stay.
bool remember_game(const Places& places, const std::string& game);

// freelancer.ini is the player's as soon as it holds anything besides what remember_game writes.
void remove_untouched_ini(const std::string& path);

}  // namespace fl::setup
