#include "game_hooks.h"

#include "config/settings.h"
#include "re/file.h"
#include "re/launcher/system.h"

namespace fl::setup {
namespace {

constexpr char kIniName[] = "freelancer.ini";

}  // namespace

std::vector<std::string> likely_game_folders() {
    // Anvil tries GameDir first. The original setup names AppPath, unverified on a retail installation.
    return {re::launcher::registry_value(true, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"),
            re::join_path(re::launcher::env_value("ProgramFiles"), "Microsoft Games\\Freelancer")};
}

bool remember_game(const re::setup::Places& places, const re::setup::Choice& choice, const re::setup::Progress&,
                   std::string* error) {
    // The engine still reads the value (not the path of the ini) in the system code page.
    std::string folder;
    if (!re::to_ansi(choice.game, &folder)) {
        *error = "Choose a game folder in the Windows system code page.";
        return false;
    }
    const std::string path = re::join_path(places.install_dir, kIniName);
    std::string text;
    if (re::file_exists(path) && !re::read_file(path, &text)) {
        *error = "Could not read " + path + ".";
        return false;
    }
    IniFile ini(text);
    ini.write("game", "folder", folder);
    if (save_ini(path, ini)) return true;
    *error = "Could not write " + path + ".";
    return false;
}

void remove_untouched_ini(const re::setup::Places& places) {
    const std::string path = re::join_path(places.install_dir, kIniName);
    std::string text;
    if (!re::read_file(path, &text)) return;
    IniFile ours;
    ours.write("game", "folder", IniFile(text).read("game", "folder"));
    if (text == ours.text()) re::remove_file(path);
}

}  // namespace fl::setup
