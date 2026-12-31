#include "options.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string_view>

#include "game_folder.h"

namespace {

struct Switch {
    std::string_view name;
    bool takes_value;
    const char* help;
    void (*store)(Options& options, const std::string& next);  // next: the following argument, "" if there is none
};

// tests/test_launcher.cpp reads the names from these rows.
constexpr Switch kSwitches[] = {
    Switch{"-help", false, "print this list", [](Options& options, const std::string&) { options.help = true; }},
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
    Switch{"-benchmark", true, "<scene@resolution>: record Windows frame and load times to benchmark.csv",
           [](Options& options, const std::string& next) { options.benchmark = next; }},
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

}  // namespace

std::string help_text() {
    std::string text;
    for (const Switch& row : kSwitches) {
        std::string name(row.name);
        name.resize(19, ' ');
        text += name + row.help + "\n";
    }
    return text;
}

Options read_options(const std::string& program, const std::vector<std::string>& arguments) {
    Options options;
    options.program = program;
    for (size_t i = 0; i < arguments.size() && options.error.empty(); ++i) {
        const std::string& name = arguments[i];
        const bool last = i + 1 == arguments.size();
        if (name.empty() || name[0] != '-') continue;
        const auto* row = std::find_if(std::begin(kSwitches), std::end(kSwitches),
                                       [&](const Switch& known) { return known.name == name; });
        const std::string next = last ? "" : arguments[i + 1];
        if (row == std::end(kSwitches)) {
            options.error = "unknown switch " + name;
        } else if (row->takes_value && last) {
            options.error = name + " needs a value";
        } else {
            row->store(options, next);
            // -skipintro takes a value only if it is 0.
            if (row->takes_value || (name == "-skipintro" && next == "0")) ++i;
        }
    }
    if (!options.record.empty() && options.story.empty()) options.story = "M13";
    if (options.game.empty()) options.game = fl::default_game_folder(options.program);
    return options;
}
