#include "game_folder.h"

#include "config/settings.h"
#include "core/files.h"
#include "player_files.h"
#include "re/file.h"
#include "re/user_dir.h"

namespace fl {

// Unlike the settings, the folder is also read in unattended runs: without it an installed program has no game.
std::string default_game_folder(const std::string& program) {
    if (!resolve(program, "EXE/Freelancer.ini").empty()) return program;
    // The setup and the launcher write the file in the code page of the system.
    const std::string named =
        re::from_ansi(load_ini(re::data_file(kAppId, program, "freelancer.ini")).read("game", "folder"));
    return named.empty() ? program : named;
}

}  // namespace fl
