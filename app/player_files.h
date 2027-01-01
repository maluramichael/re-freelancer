// Where the files the game writes go: freelancer.ini, freelancer.log and the folder of the saved games.
#pragma once
#include <string>

namespace fl {

inline constexpr char kAppId[] = "re-freelancer";  // Info::id of the launcher, names the user folder

// `name` in the user folder if it is there already, else in write_dir. So a file written while the folder of the
// program was read only keeps winning, as re::data_file reads it.
std::string player_path(const std::string& user_folder, const std::string& write_dir, const std::string& name);
// For writing: beside the program, or in the user folder if that folder is read only.
std::string player_path(const std::string& program, const std::string& name);

}  // namespace fl
