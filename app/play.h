// The game as the player starts it: films, main menu and what follows, in a window.
#pragma once
#include <string>

#include "core/log_sink.h"
#include "game/front_end.h"

namespace fl {

struct PlayOptions {
    std::string game;      // game folder
    std::string program;   // folder of the program: freelancer.ini lives there if it can be written (player_files.h)
    std::string renderer;  // "", "auto" or "gdi" (software); "" leaves it to the ini
    std::string shot;      // write one picture of the main menu there instead of opening a window
    bool skip_films = false;
    bool play_films = false;  // whatever the ini says
    FlightStart flight;
    double after = 0;      // seconds flown before the picture of -shot; without -shot the program ends after them
    std::string story;     // plays a new game to the success of this mission by itself (-story), "" for none
    std::string record;    // -showcase-record: the video that -story is filmed into, "" for none
    double speed = 1;      // -showcase-speed: game seconds in a second of the video
    bool nomusic = false;  // -showcase-nomusic
    LogSink log;           // freelancer.log, empty in unattended runs
};

// Returns the exit code of the program.
int play(const PlayOptions& options);

}  // namespace fl
