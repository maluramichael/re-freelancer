// Can the setup use a folder as the player's installation of the game? No window, tested by freelancer_test.
// Folders are in UTF-8.
#pragma once
#include <string>
#include <vector>

namespace fl::setup {

// "" if the folder can be used, otherwise what is wrong with it, in words for the player.
std::string game_folder_problem(const std::string& folder);

// The first of the folders that can be used, "" if none can.
std::string first_usable(const std::vector<std::string>& folders);

}  // namespace fl::setup
