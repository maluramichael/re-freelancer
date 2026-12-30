// The saves of a folder: every `*.fl` in it is one, `autosave.fl` the one the game writes by itself.
#pragma once
#include <string>
#include <vector>

#include "data/save.h"

namespace fl {

struct SaveSlot {
    std::string file;  // the whole path
    std::string description;
    long long time = 0;  // seconds since 1970, 0: the save does not say
    bool autosave = false;
    PlayerState player;
};

// The saves there is something to continue from, newest first. A file that cannot be read is left out. `older` is the
// autosave of a version before the folder: it counts as long as the folder has none of its own.
std::vector<SaveSlot> list_saves(const std::string& folder, const std::string& older = "");

// A new file `save-<number>.fl`, saved as of now. Returns its path, "" if it cannot be written.
std::string write_save(const std::string& folder, const PlayerState& player, const std::string& description);

// false if the file cannot be removed.
bool delete_save(const std::string& file);

}  // namespace fl
