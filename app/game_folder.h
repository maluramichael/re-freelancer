// Where the program looks for the game when -data names no folder.
#pragma once
#include <string>

namespace fl {

// The folder of the program if the game lies there, else what freelancer.ini next to the program names ([game] folder,
// written by the setup), else the folder of the program.
std::string default_game_folder(const std::string& program);

}  // namespace fl
