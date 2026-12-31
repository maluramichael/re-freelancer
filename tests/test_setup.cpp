// The parts of the setup without a window, and how the installed program finds the game (docs/installer.md). The whole
// round of installing, starting and removing is tools/setup_test.py.
#include <string>

#include "app/game_folder.h"
#include "config/settings.h"
#include "core/files.h"
#include "re/file.h"
#include "re/test.h"
#include "setup/game_check.h"

#include "temp_folder.h"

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

// The setup and the launcher write freelancer.ini in the code page of the system, the engine takes UTF-8.
RE_TEST(program_reads_the_folder_of_its_ini_in_the_code_page) {
    const std::string umlaut = "Spi\xc3\xa4l";
    std::string stored;
    if (!re::to_ansi(umlaut, &stored)) return;  // no umlaut in the code page of this computer
    const std::string program = make_temp_folder("re-freelancer-test-code-page");
    re::IniFile ini = fl::new_ini();
    ini.set("game", "folder", umlaut);
    check(fl::save_ini(program + "/freelancer.ini", ini), "the ini is written");
    check(ini.text() == "[game]\r\nfolder = " + stored + "\r\n", "in the code page on disk");
    check(fl::default_game_folder(program) == umlaut, "the folder is UTF-8 from here on");
    re::remove_file(program + "/freelancer.ini");
    re::remove_dir(program);
}

RE_TEST_DATA(data_program_takes_the_folder_from_its_ini) {
    check(fl::default_game_folder(game_dir) == game_dir, "the game next to the program comes first");
    const std::string program = make_temp_folder("re-freelancer-test-program");
    re::IniFile ini = fl::new_ini();
    ini.set("game", "folder", game_dir);
    check(fl::save_ini(program + "/freelancer.ini", ini), "the ini is written");
    check(fl::default_game_folder(program) == game_dir, "the folder of the ini");
    re::remove_file(program + "/freelancer.ini");
    re::remove_dir(program);
}
