// The player's state and the save file: an INI in the form of the original's ([Player], money, base, cargo).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "core/files.h"
#include "data/install.h"
#include "data/loadout.h"

namespace fl {

struct PlayerState {
    int money = 0;
    std::string ship = "ge_fighter";
    std::string base;                  // where one stands or stood last
    std::map<std::string, int> cargo;  // goods by nickname
    int rank = 0;                      // what a dealer asks for before it shows its better goods
    std::vector<Mounted> equipment;    // what the ship carries; empty: the flight chooses
};

// The original's files may be encrypted ("FLS1"); plain ones come back as they are.
Bytes decode_save(Bytes bytes);
PlayerState parse_player(const Bytes& bytes);
std::string player_text(const PlayerState& player);
// What a new game starts with: EXE/NewPlayer.FL. Throws std::runtime_error if it cannot be read.
PlayerState load_new_player(const Install& install);
// false if the file cannot be written.
bool write_player(const std::string& path, const PlayerState& player);

}  // namespace fl
