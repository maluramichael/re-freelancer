#pragma once

#include <string>
#include <vector>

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
    std::string benchmark;
    bool check = false;
    bool skip_films = false;
    bool play_films = false;
    fl::FlightStart flight;
    double after = 0;
    std::string story;
    std::string record;
    double speed = 1;
    bool nomusic = false;
    bool help = false;
    std::string error;  // what is wrong with the command line, "" if nothing is
};

// `program` is the folder of the program, `arguments` come without its name, all in UTF-8.
// The first unknown switch or switch without its value is named in error.
Options read_options(const std::string& program, const std::vector<std::string>& arguments);
// One line per switch, its name first.
std::string help_text();
