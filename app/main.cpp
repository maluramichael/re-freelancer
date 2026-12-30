// freelancer: the switches are the table in options.cpp.
// Without switches: the films of the original, then the main menu. Without -data the game folder is the folder of the
// program if the game lies there, else the one freelancer.ini next to the program names ([game] folder, written by the
// setup). -system, -at and -ship show one system or ship instead of playing. In the window Escape closes and Alt+Enter
// switches between window and full screen. -showcase-record films unseen and without a sound device, in 1920x1080.
#include <cstdio>
#include <exception>
#include <string>

#include "assets/material.h"
#include "assets/model.h"
#include "check.h"
#include "core/background.h"
#include "core/bmp.h"
#include "core/files.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "data/texts.h"
#include "game/story_kit.h"
#include "options.h"
#include "play.h"
#include "re/background.h"
#include "re/log.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"
#include "viewer.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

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

// freelancer.log beside the program, for the report of a start that failed. An unattended run and a test write none.
fl::LogSink open_log(const std::string& program) {
    if (re::background_mode(fl::kBackgroundVariable)) return {};
    // NOLINTNEXTLINE(misc-const-correctness): converted below on Windows
    std::string path = program + "/freelancer.log";
#ifdef _WIN32
    // anvil takes UTF-8, argv[0] is in the code page of the system: a user name with an umlaut would get no log.
    std::wstring wide(path.size(), L'\0');
    wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, path.data(), static_cast<int>(path.size()), &wide[0],
                                                        static_cast<int>(wide.size()))));
    path.assign(wide.size() * 3, '\0');
    path.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                                        &path[0], static_cast<int>(path.size()), nullptr, nullptr)));
#endif
    re::log_open(path);
    return [](const std::string& line) { re::log_line("%s", line.c_str()); };
}

int show(const Options& options, const fl::LogSink& log) {
    // The pilot would never reach an unknown mission and play the whole story.
    const std::string story = options.story.empty() ? "" : fl::story_mission(options.story);
    if (options.ship.empty() && options.system.empty() && options.at.empty())
        return fl::play({options.game, options.program, options.renderer, options.shot, options.skip_films,
                         options.play_films, options.flight, options.after, story, options.record, options.speed,
                         options.nomusic, log});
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
    if (!options.error.empty()) {
        std::fprintf(stderr, "freelancer: %s\n", options.error.c_str());
        return 2;
    }
    if (options.help) {
        std::fputs(help_text().c_str(), stdout);
        return 0;
    }
    fl::LogSink log;
    try {
        if (options.check) return fl::check_installation(options.game);
        log = open_log(options.program);
        return show(options, log);
    } catch (const std::exception& error) {
        fl::tell(log, std::string("error: ") + error.what());
        std::printf("%s\n", error.what());
        fl::show_error(error.what());
        return 2;
    }
}
