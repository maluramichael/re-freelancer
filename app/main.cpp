// freelancer [-data <game folder>] [-system <nickname>] [-at <object>] [-ship <nickname>]
//            [-renderer auto|d3d9|gdi] [-shot <file.bmp>] [-check]
// There is no menu yet: the program shows the system the story begins in, the camera circling its planet. -ship shows
// one ship instead. Escape closes, Alt+Enter switches between window and full screen. -shot writes one picture without
// a window, -check reads the whole installation. Without -data the game folder is the folder of the program.
#include <cstdio>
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
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"
#include "viewer.h"

namespace {

struct Options {
    std::string game;
    std::string system = "Li01";  // where the story begins
    std::string at;               // object to look at, "" for the largest planet
    std::string ship;
    std::string renderer = "auto";
    std::string shot;
    bool check = false;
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

Options read_options(int argc, char** argv) {
    Options options;
    options.game = folder_of(argc > 0 ? argv[0] : "");
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "-check") options.check = true;
        if (i + 1 < argc) set_option(options, name, argv[i + 1]);
    }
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
    const fl::StarSystem system = fl::load_system(install, options.system);
    const fl::Scenery scenery = fl::load_scenery(install, system);
    const size_t focus = fl::focus_body(scenery, options.at);
    const std::string name = fl::load_texts(install).name(system.name);
    return present(options, "re-freelancer: " + (name.empty() ? system.nickname : name),
                   [&](double seconds, float aspect) {
                       return fl::show_system(scenery, focus, static_cast<float>(seconds * 0.05), aspect);
                   });
}

int show(const Options& options) {
    const fl::Install install = fl::open_install(options.game);
    return options.ship.empty() ? show_system(options, install) : show_ship(options, install);
}

}  // namespace

int main(int argc, char** argv) {
    const Options options = read_options(argc, argv);
    try {
        return options.check ? fl::check_installation(options.game) : show(options);
    } catch (const std::exception& error) {
        std::printf("%s\n", error.what());
        fl::show_error(error.what());
        return 2;
    }
}
