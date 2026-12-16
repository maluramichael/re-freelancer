// -check: reads every INI and UTF file of the installation and reports what it cannot load.
#pragma once
#include <string>

namespace fl {

// 0 if everything was read, 1 if a file is unreadable. Throws std::runtime_error if `game` is not a game folder.
int check_installation(const std::string& game);

}  // namespace fl
