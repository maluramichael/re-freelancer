// The parts of the setup without a window, and how the installed program finds the game (docs/installer.md). The whole
// round of installing, starting and removing is tools/setup-test.ps1.
#include <string>

#include "app/game_folder.h"
#include "config/settings.h"
#include "re/test.h"
#include "setup/game_check.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

using re::test::check;

}  // namespace

RE_TEST(setup_refuses_a_folder_without_the_game) {
    check(!fl::setup::game_folder_problem("").empty(), "no folder chosen");
    check(!fl::setup::game_folder_problem("no/such/folder").empty(), "a folder that is not there");
    check(fl::setup::first_usable({"", "no/such/folder"}).empty(), "nothing to offer");
    check(fl::default_game_folder("no/such/folder") == "no/such/folder", "without an ini the program's own folder");
}

RE_TEST_DATA(data_setup_accepts_the_installation) {
    const std::string problem = fl::setup::game_folder_problem(game_dir);
    check(problem.empty(), "the installation is accepted: " + problem);
    check(fl::setup::first_usable({"no/such/folder", game_dir}) == game_dir, "the usable folder is offered");
}

#ifdef _WIN32
RE_TEST_DATA(data_program_takes_the_folder_from_its_ini) {
    check(fl::default_game_folder(game_dir) == game_dir, "the game next to the program comes first");
    char temp[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, temp);
    const std::string program = std::string(temp) + "re-freelancer-test-program";
    CreateDirectoryA(program.c_str(), nullptr);
    fl::IniFile ini;
    ini.write("game", "folder", game_dir);
    check(fl::save_ini(program + "/freelancer.ini", ini), "the ini is written");
    check(fl::default_game_folder(program) == game_dir, "the folder of the ini");
    DeleteFileA((program + "/freelancer.ini").c_str());
    RemoveDirectoryA(program.c_str());
}
#endif
