#include "player_files.h"

#include "re/file.h"
#include "re/user_dir.h"

namespace fl {

std::string player_path(const std::string& user_folder, const std::string& write_dir, const std::string& name) {
    const std::string user = re::join_path(user_folder, name);
    // The saves are a folder, and re::data_file only sees files.
    return re::file_exists(user) || re::dir_exists(user) ? user : re::join_path(write_dir, name);
}

std::string player_path(const std::string& program, const std::string& name) {
    return player_path(re::user_dir(kAppId), re::data_dir(kAppId, program), name);
}

}  // namespace fl
