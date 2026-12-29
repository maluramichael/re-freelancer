// freelancer [-data <game folder>] [-skipintro [0]] [-renderer auto|gdi] [-shot <file.bmp>] [-check]
//            [-system <nickname>] [-at <object>] [-ship <nickname>]
//            [-start <base or object>] [-autopilot <base>] [-timefactor <n>] [-after <seconds>] [-story <mission>]
//            [-mission <mission>]
//            [-showcase-record <file.mp4>] [-showcase-speed <n>] [-showcase-nomusic]
// Without switches: the films of the original, then the main menu. Without -data the game folder is the folder of the
// program if the game lies there, else the one freelancer.ini next to the program names ([game] folder, written by the
// setup). -start begins flying there, -autopilot lets the ship fly to a base, -timefactor runs the flight faster,
// -after flies that long before -shot takes its picture; without -shot the program ends after that many seconds.
// -skipintro 0 shows the films even if the ini leaves them out. -system, -at and -ship show one system or ship instead
// -story plays a new game by itself: the story pilot (pilot/) flies it to the success of that mission (M01a .. M13),
// says how each went and the program ends; -timefactor then says how many times faster than real time it may go.
// -mission lets the player take over at the start of that mission, with a ship and money that fit it; nothing is saved.
// -showcase-record films -story (without it the whole story, M13) into an MP4 of 1920x1080, unseen and without a sound
// device; ffmpeg has to be in PATH. -showcase-speed puts that many game seconds into one of the video,
// -showcase-nomusic leaves the music out. (Escape closes). Alt+Enter switches between window and full screen. -shot
// writes one picture without a window, -check reads the whole installation.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "assets/material.h"
#include "assets/model.h"
#include "check.h"
#include "core/bmp.h"
#include "core/files.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "data/texts.h"
#include "game/story_kit.h"
#include "game_folder.h"
#include "play.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"
#include "viewer.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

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

std::string folder_of(const std::string& program) {
    const size_t slash = program.find_last_of("\\/");
    return slash == std::string::npos ? "." : program.substr(0, slash);
}

void set_option(Options& options, const std::string& name, const std::string& value) {
    if (name == "-data") options.game = value;
    if (name == "-system") options.system = value;
    if (name == "-at") options.at = value;
    if (name == "-ship") options.ship = value;
    if (name == "-renderer") options.renderer = value;
    if (name == "-shot") options.shot = value;
}

void set_flight_option(Options& options, const std::string& name, const std::string& value) {
    if (name == "-start") options.flight.place = value;
    if (name == "-autopilot") options.flight.autopilot = value;
    if (name == "-timefactor") options.flight.time_factor = std::atoi(value.c_str());
    if (name == "-after") options.after = std::atof(value.c_str());
    if (name == "-story") options.story = value;
    if (name == "-mission") options.flight.from_mission = value;
}

void set_showcase_option(Options& options, const std::string& name, const std::string& value) {
    if (name == "-showcase-record") options.record = value;
    if (name == "-showcase-speed") options.speed = std::atof(value.c_str());
}

Options read_options(int argc, char** argv) {
    Options options;
    options.program = folder_of(argc > 0 ? argv[0] : "");
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "-check") options.check = true;
        if (name == "-showcase-nomusic") options.nomusic = true;
        if (name == "-skipintro") {
            options.play_films = i + 1 < argc && std::string(argv[i + 1]) == "0";
            options.skip_films = !options.play_films;
        }
        if (i + 1 < argc) {
            set_option(options, name, argv[i + 1]);
            set_flight_option(options, name, argv[i + 1]);
            set_showcase_option(options, name, argv[i + 1]);
        }
    }
    if (!options.record.empty() && options.story.empty()) options.story = "M13";
    if (options.game.empty()) options.game = fl::default_game_folder(options.program);
    return options;
}

// Writes the picture of the first moment, or shows the scene in the window.
int present(const Options& options, const std::string& title, const fl::SceneAt& scene_at) {
    if (options.shot.empty()) return fl::run_viewer(title, scene_at, options.renderer);
    fl::write_bmp(options.shot, fl::render_software(scene_at(0.0, 16.0f / 9.0f), 1920, 1080));
    return 0;
}

int show_ship(const Options& options, const fl::Install& install) {
    const fl::ShipArch arch = fl::find_ship(install, options.ship);
    const fl::Utf utf = fl::Utf::parse(fl::read_file(arch.model));
    const fl::Model model = fl::load_model(utf);
    fl::MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(fl::Utf::parse(fl::read_file(path)));
    return present(options, "re-freelancer: " + arch.nickname, [&](double seconds, float aspect) {
        return fl::show_model(model, materials, static_cast<float>(0.6 + seconds * 0.5), aspect);
    });
}

int show_system(const Options& options, const fl::Install& install) {
    // Li01: where the story begins.
    const fl::StarSystem system = fl::load_system(install, options.system.empty() ? "Li01" : options.system);
    const fl::Scenery scenery = fl::load_scenery(install, system);
    const size_t focus = fl::focus_body(scenery, options.at);
    const std::string name = fl::load_texts(install).name(system.name);
    return present(options, "re-freelancer: " + (name.empty() ? system.nickname : name),
                   [&](double seconds, float aspect) {
                       return fl::show_system(scenery, focus, static_cast<float>(seconds * 0.05), aspect);
                   });
}

int show(const Options& options) {
    // The pilot would never reach an unknown mission and play the whole story.
    const std::string story = options.story.empty() ? "" : fl::story_mission(options.story);
    if (options.ship.empty() && options.system.empty() && options.at.empty())
        return fl::play({options.game, options.program, options.renderer, options.shot, options.skip_films,
                         options.play_films, options.flight, options.after, story, options.record, options.speed,
                         options.nomusic});
    const fl::Install install = fl::open_install(options.game);
    return options.ship.empty() ? show_system(options, install) : show_ship(options, install);
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    // ponytail: still a console program so that the developer switches can print. A console that was opened only for
    // this process (double click, shortcut) is closed at once, it flashes for a moment.
    DWORD owner = 0;
    if (GetConsoleProcessList(&owner, 1) == 1) FreeConsole();
#endif
    const Options options = read_options(argc, argv);
    try {
        return options.check ? fl::check_installation(options.game) : show(options);
    } catch (const std::exception& error) {
        std::printf("%s\n", error.what());
        fl::show_error(error.what());
        return 2;
    }
}
