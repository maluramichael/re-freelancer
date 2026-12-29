#pragma once

#include <string>

#include "game/front_end.h"

// What the command line of freelancer asks for.
struct Options {
    std::string game;
    std::string program;  // folder of the program
    std::string system;
    std::string at;  // object to look at, "" for the largest planet
    std::string ship;
    std::string renderer;
    std::string shot;
    bool check = false;
    bool skip_films = false;
    bool play_films = false;
    fl::FlightStart flight;
    double after = 0;
    std::string story;
    std::string record;
    double speed = 1;
    bool nomusic = false;
};

// An unknown switch and a switch without its value are ignored.
Options read_options(int argc, char** argv);
