// freelancer.ini next to the program: our own settings, not the files of the game. Lines the engine does not know are
// kept when it writes (playbook section 10).
#pragma once
#include <string>

#include "re/ini.h"
#include "re/perf.h"

namespace fl {

// What the ini holds, with the defaults for what is missing or unreadable.
struct Settings {
    bool borderless = false;  // [display] window = windowed|borderless
    int width = 1280;         // [display] width, height of the window
    int height = 720;
    bool gdi = false;              // [display] renderer = auto|gdi
    bool half_resolution = false;  // [display] half_resolution = 0|1: of the software renderer's scene
    // [display] performance_display = off|small|detailed, performance_corner = top_left|...
    re::perf::Level performance_display = re::perf::kDefaultLevel;
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;
    int music_volume = 70;  // [audio] music, sound: 0..100
    int sound_volume = 100;
    bool skip_intro = true;      // [game] skip_intro = 0|1
    int mouse_sensitivity = 50;  // [controls] mouse_sensitivity, 10..100: the original's slider
    bool cheats = false;         // [testing] cheats = 0|1: the tab Cheats of the options (the teleporter)
};

Settings read_settings(const re::IniFile& ini);

// freelancer.ini with our rules: in the code page of the system (the setup writes the game folder that way), quotes
// are part of a value, a new file gets CRLF. `text` is the whole file.
re::IniFile new_ini(const std::string& text = "");
// Empty for a missing file.
re::IniFile load_ini(const std::string& path);
// false if the file cannot be written.
bool save_ini(const std::string& path, const re::IniFile& ini);

}  // namespace fl
