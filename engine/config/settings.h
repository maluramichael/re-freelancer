// freelancer.ini next to the program: our own settings, not the files of the game. Lines the engine does not know are
// kept when it writes (playbook section 10).
#pragma once
#include <string>
#include <vector>

#include "re/perf.h"

namespace fl {

class IniFile {
public:
    // Text of a whole file; "" for none.
    explicit IniFile(const std::string& text = "");

    // "" if there is no such entry. Section and key ignore case.
    std::string read(const std::string& section, const std::string& key) const;
    void write(const std::string& section, const std::string& key, const std::string& value);
    std::string text() const;

private:
    // Index of the line with the key, or of the place to put it (`found` false).
    size_t find(const std::string& section, const std::string& key, bool& found) const;

    std::vector<std::string> lines_;
};

// What IniFile holds, with the defaults for what is missing or unreadable.
struct Settings {
    bool borderless = false;  // [display] window = windowed|borderless
    int width = 1280;         // [display] width, height of the window
    int height = 720;
    bool gdi = false;              // [display] renderer = auto|gdi
    bool half_resolution = false;  // [display] half_resolution = 0|1: of the software renderer's scene
    // [display] performance_display = off|small|detailed, performance_corner = top_left|...
    re::perf::Level performance_display = re::perf::kDefaultLevel;
    re::perf::Corner performance_corner = re::perf::kDefaultCorner;
    int music_volume = 70;  // [audio] music_volume, sfx_volume: 0..100
    int sound_volume = 100;
    bool skip_intro = true;      // [game] skip_intro = 0|1
    int mouse_sensitivity = 50;  // [controls] mouse_sensitivity, 10..100: the original's slider
    bool cheats = false;         // [testing] cheats = 0|1: the tab Cheats of the options (the teleporter)
};

Settings read_settings(const IniFile& ini);

// The text of an entry as engine and F10 menu take it: a volume an older release wrote is found under its old name, and
// a switch in words (yes, off) is 1 or 0. "" if there is none.
std::string setting_text(const IniFile& ini, const std::string& section, const std::string& key);

// "" for a missing file.
IniFile load_ini(const std::string& path);
// false if the file cannot be written.
bool save_ini(const std::string& path, const IniFile& ini);

}  // namespace fl
