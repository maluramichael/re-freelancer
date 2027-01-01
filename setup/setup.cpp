#include <windows.h>

#include "anvil_setup.h"
#include "game_check.h"
#include "game_hooks.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    auto spec = re::setup::packed_spec();
    spec.display_name = spec.name;
    spec.publisher = spec.name;
    spec.background_env = "FREELANCER_BACKGROUND";
    spec.menu_folder = spec.name;
    spec.links = {{spec.name, spec.launcher, "", false}, {spec.name, spec.launcher, "", true}};
    spec.remove = {"freelancer.log"};
    spec.game_value = fl::setup::kGameValue;
    spec.silent_uses_likely = true;
    spec.check = fl::setup::check_game;
    spec.likely_folders = fl::setup::likely_game_folders;
    spec.after_install = fl::setup::remember_game;
    spec.after_uninstall = fl::setup::remove_untouched_ini;
    spec.texts.intro =
        "re-freelancer is a new engine for Freelancer (2003), early in development. It needs your own "
        "installed copy of the game, only reads it and does not include any of it.";
    spec.texts.game_label = "Game folder (the installation with EXE and DATA):";
    spec.texts.browse_title = "Choose the folder Freelancer is installed in (it contains EXE and DATA).";
    return re::setup::run(instance, spec);
}
