#include "game_check.h"

#include <exception>

#include "data/install.h"
#include "re/file.h"
#include "re/launcher/system.h"

namespace fl::setup {
namespace {

bool has_file(const Install& install, const std::string& key) {
    for (const DataFile& file : install.data_files)
        if (file.key == key && !file.path.empty()) return true;
    return false;
}

}  // namespace

std::vector<std::string> likely_game_folders() {
    // The original setup names AppPath, unverified on a retail installation.
    constexpr bool kWholeMachine = true;  // HKEY_LOCAL_MACHINE
    return {
        re::launcher::registry_value(kWholeMachine, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"),
        re::join_path(re::launcher::env_value("ProgramFiles"), "Microsoft Games\\Freelancer")};
}

// The engine only reads data, so no version of the programs is checked. What is asked for is what a new game opens
// first: the lists of the universe, its objects and the ships.
std::string game_folder_problem(const std::string& folder) {
    if (folder.empty()) return "Choose the folder your copy of Freelancer is installed in.";
    try {
        const Install install = open_install(folder);
        for (const char* key : {"universe", "solar", "ships"})
            if (!has_file(install, key))
                return std::string("The installation is incomplete: a data file is missing (") + key + ").";
    } catch (const std::exception&) {
        return "No installation of Freelancer here: EXE\\Freelancer.ini or the DATA folder is missing.";
    }
    return "";
}

re::setup::GameCheck check_game(const std::string& folder) {
    using re::setup::GameState;
    const std::string problem = game_folder_problem(folder);
    if (!problem.empty()) return {GameState::Missing, problem};
    // Reject before installation if freelancer.ini cannot represent the path.
    std::string stored;
    if (!re::to_ansi(folder, &stored)) return {GameState::Missing, "Choose a folder in the Windows system code page."};
    return {GameState::Known, "Game found. Ready to install."};
}

}  // namespace fl::setup
