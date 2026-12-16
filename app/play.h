// The game as the player starts it: films, main menu and what follows, in a window.
#pragma once
#include <string>

#include "game/front_end.h"

namespace fl {

struct PlayOptions {
    std::string game;      // game folder
    std::string program;   // folder of the program: freelancer.ini lives there
    std::string renderer;  // "", "auto", "d3d9" or "gdi"; "" leaves it to the ini
    std::string shot;      // write one picture of the main menu there instead of opening a window
    bool skip_films = false;
    FlightStart flight;
    double after = 0;  // seconds flown before the picture of -shot
};

// Returns the exit code of the program.
int play(const PlayOptions& options);

}  // namespace fl
