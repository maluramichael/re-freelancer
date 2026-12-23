// The offers of a job board: who wants what destroyed where, for how much and in which words. Made from the tables of
// data/jobs.h by a dice, so the same seed gives the same board. No window, no flight.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/jobs.h"
#include "data/reputation.h"
#include "data/texts.h"

namespace fl {

class Archive;

enum class JobKind { Solars, Assassinate, Ships };

// A station or platform to destroy.
struct JobTarget {
    std::string archetype, loadout;
    bool big = false;
    float hull = 0;
    Vec3 offset;  // from the middle of the battle
    std::uint32_t name = 0;
    std::string pilot;  // of its turrets
};

// Kept in the save: a new member goes into io() too, and kJobVersion (game/job.cpp) up.
struct JobOffer {
    JobKind kind = JobKind::Ships;
    std::string base, system, zone;  // where it is offered, where it is flown
    std::string group, hostile;      // who pays, who is to be fought
    Vec3 place;                      // the middle of the battle
    float difficulty = 0;
    int pay = 0;
    std::uint32_t seed = 1;       // of the waves
    std::set<std::string> flags;  // the choices of the tree that were yes, lower case
    std::vector<JobTarget> solars;
    std::string loot;                               // the item the target drops, "" for none
    std::string target;                             // the name of who is to be killed, "" for nobody
    std::string text, headline, reward, failure;    // in the words of the game
    std::map<std::string, std::string> objectives;  // by the names of the tree, lower case

    bool has(const char* flag) const { return flags.count(flag) > 0; }
    void io(Archive& a);
};

// What the board has to know.
struct JobAsk {
    const JobBook& book;
    const JobPlaces& places;
    const FactionBook& factions;
    const Reputation& reputation;
    const Texts& texts;
    std::string base, system;
    std::uint32_t base_name = 0;
    float player = 0;  // story_difficulty()
};

// A difficulty between `low` and `high` that suits the player; below 0 if the band does not.
float roll_difficulty(float player, float low, float high, Dice& dice);
// So long the player has to come back to a fight, in seconds (assumed; the text has a gap for the number).
constexpr int kReturnSeconds = 60;
// The number the board shows for a difficulty.
int shown_difficulty(float difficulty);
std::vector<JobOffer> make_offers(const JobAsk& ask, const JobBoardData& board, std::uint32_t seed);

}  // namespace fl
