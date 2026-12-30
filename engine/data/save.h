// The player's state and the save file: an INI in the form of the original's ([Player], money, base, cargo), plus our
// own [Story]: the missions done, the one under way and the save point it goes on at. The original never reads that.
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
    float hull = 1;                           // of the ship's hit points, what is left: damage stays until repaired
    std::string base;                         // where one stands or stood last
    std::map<std::string, int> cargo;         // goods by nickname
    std::map<std::string, float> reputation;  // by group, empty: that of a new game
    int rank = 0;                             // what a dealer asks for before it shows its better goods
    std::vector<Mounted> equipment;           // what the ship carries; empty: the flight chooses
    std::vector<std::string> done;            // story missions finished, in the order they were
    std::string mission;                      // the story mission under way, "" between missions
    std::string resume;       // the trigger that mission goes on at (its last Save act), "" before the first
    int worth_due = 0;        // between two missions: the next one comes when the player is worth this, 0: none waits
    Bytes state;              // the whole mission at that Save act (game/story), empty if the save has none
    Bytes job;                // the job from a board (game/job), empty without one
    std::string description;  // what a list of saves says about this one, UTF-8
    long long time = 0;       // when it was saved, seconds since 1970, 0: not said

    // Is there something to continue: a base to stand on or a mission to go on with?
    bool loadable() const { return !base.empty() || !resume.empty(); }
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
