#include "options.h"

#include <cstdlib>
#include <string_view>

#include "game_folder.h"

namespace {

struct Switch {
    std::string_view name;
    bool takes_value;  // and is ignored as the last argument
    const char* help;
    void (*store)(Options& options, const std::string& next);  // next: the following argument, "" if there is none
};

// tests/test_launcher.cpp reads the names from these rows.
constexpr Switch kSwitches[] = {
    Switch{"-data", true, "<game folder>: where the game lies",
           [](Options& options, const std::string& next) { options.game = next; }},
    Switch{"-skipintro", false, "[0]: leave the films out, 0 shows them even if the ini leaves them out",
           [](Options& options, const std::string& next) {
               options.play_films = next == "0";
               options.skip_films = !options.play_films;
           }},
    Switch{"-renderer", true, "auto|gdi: how the window is drawn",
           [](Options& options, const std::string& next) { options.renderer = next; }},
    Switch{"-shot", true, "<file.bmp>: write one picture without a window",
           [](Options& options, const std::string& next) { options.shot = next; }},
    Switch{"-check", false, "read the whole installation",
           [](Options& options, const std::string&) { options.check = true; }},
    Switch{"-system", true, "<nickname>: show one system",
           [](Options& options, const std::string& next) { options.system = next; }},
    Switch{"-at", true, "<object>: show a system, looking at this object",
           [](Options& options, const std::string& next) { options.at = next; }},
    Switch{"-ship", true, "<nickname>: show one ship",
           [](Options& options, const std::string& next) { options.ship = next; }},
    Switch{"-start", true, "<base or object>: begin flying there",
           [](Options& options, const std::string& next) { options.flight.place = next; }},
    Switch{"-autopilot", true, "<base>: let the ship fly to a base",
           [](Options& options, const std::string& next) { options.flight.autopilot = next; }},
    Switch{"-timefactor", true, "<n>: run the flight faster, with -story how many times real time it may go",
           [](Options& options, const std::string& next) { options.flight.time_factor = std::atoi(next.c_str()); }},
    Switch{"-after", true, "<seconds>: fly that long before -shot takes its picture, without -shot then end",
           [](Options& options, const std::string& next) { options.after = std::atof(next.c_str()); }},
    Switch{"-story", true, "<mission>: the story pilot plays a new game up to the success of M01a .. M13",
           [](Options& options, const std::string& next) { options.story = next; }},
    Switch{"-mission", true, "<mission>: take over at its start with a fitting ship and money, nothing is saved",
           [](Options& options, const std::string& next) { options.flight.from_mission = next; }},
    Switch{"-showcase-record", true, "<file.mp4>: film -story (without it M13), needs ffmpeg in PATH",
           [](Options& options, const std::string& next) { options.record = next; }},
    Switch{"-showcase-speed", true, "<n>: game seconds in one second of the video",
           [](Options& options, const std::string& next) { options.speed = std::atof(next.c_str()); }},
    Switch{"-showcase-nomusic", false, "leave the music out of the video",
           [](Options& options, const std::string&) { options.nomusic = true; }},
};

std::string folder_of(const std::string& program) {
    const size_t slash = program.find_last_of("\\/");
    return slash == std::string::npos ? "." : program.substr(0, slash);
}

}  // namespace

Options read_options(int argc, char** argv) {
    Options options;
    options.program = folder_of(argc > 0 ? argv[0] : "");
    // A value is looked at as a switch name too, so no argument is skipped.
    for (int i = 1; i < argc; ++i) {
        const std::string_view name = argv[i];
        const bool has_next = i + 1 < argc;
        for (const Switch& row : kSwitches)
            if (row.name == name && (has_next || !row.takes_value)) row.store(options, has_next ? argv[i + 1] : "");
    }
    if (!options.record.empty() && options.story.empty()) options.story = "M13";
    if (options.game.empty()) options.game = fl::default_game_folder(options.program);
    return options;
}
