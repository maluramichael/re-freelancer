// freelancer [-data <game folder>] [-ship <nickname>] [-renderer auto|d3d9|gdi] [-shot <file.bmp>] [-check]
// There is no menu yet: the program shows the player's first ship, turning. Escape closes, Alt+Enter switches between
// window and full screen. -shot writes one picture without a window, -check reads the whole installation.
// Without -data the game folder is the folder of the program.
#include <cstdio>
#include <exception>
#include <string>

#include "assets/material.h"
#include "assets/model.h"
#include "check.h"
#include "core/bmp.h"
#include "core/files.h"
#include "data/install.h"
#include "data/ships.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "viewer.h"

namespace {

struct Options {
    std::string game;
    std::string ship = "li_fighter";  // the ship the story begins with
    std::string renderer = "auto";
    std::string shot;
    bool check = false;
};

std::string folder_of(const std::string& program) {
    const size_t slash = program.find_last_of("\\/");
    return slash == std::string::npos ? "." : program.substr(0, slash);
}

Options read_options(int argc, char** argv) {
    Options options;
    options.game = folder_of(argc > 0 ? argv[0] : "");
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name == "-check") options.check = true;
        if (i + 1 >= argc) continue;
        if (name == "-data") options.game = argv[i + 1];
        if (name == "-ship") options.ship = argv[i + 1];
        if (name == "-renderer") options.renderer = argv[i + 1];
        if (name == "-shot") options.shot = argv[i + 1];
    }
    return options;
}

int show_ship(const Options& options) {
    const fl::Install install = fl::open_install(options.game);
    const fl::ShipArch arch = fl::find_ship(install, options.ship);
    const fl::Utf utf = fl::Utf::parse(fl::read_file(arch.model));
    const fl::Model model = fl::load_model(utf);
    fl::MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(fl::Utf::parse(fl::read_file(path)));

    if (options.shot.empty()) return fl::run_viewer(model, materials, options.renderer);
    const fl::Scene scene = fl::show_model(model, materials, 0.6f, 16.0f / 9.0f);
    fl::write_bmp(options.shot, fl::render_software(scene, 1920, 1080));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const Options options = read_options(argc, argv);
    try {
        return options.check ? fl::check_installation(options.game) : show_ship(options);
    } catch (const std::exception& error) {
        std::printf("%s\n", error.what());
        fl::show_error(error.what());
        return 2;
    }
}
