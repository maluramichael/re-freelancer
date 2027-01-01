// Can the setup use a folder as the player's installation of the game? No window, tested by freelancer_test.
// Folders are in UTF-8.
#pragma once
#include <string>

#include "re/setup.h"

namespace fl::setup {

// "" if the folder can be used, otherwise what is wrong with it, in words for the player.
std::string game_folder_problem(const std::string& folder);

re::setup::GameCheck check_game(const std::string& folder);

}  // namespace fl::setup
