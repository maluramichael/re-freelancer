// What the random missions of the job board are made of, from DATA/MISSIONS and DATA/RANDOMMISSIONS: who offers how
// many on a base, what they pay, how strong the enemies are, the tree of choices one offer walks through with its
// texts, the solars and the loot. docs/formate.md says what the files give and what is assumed.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/math.h"
#include "data/install.h"
#include "data/loot.h"
#include "data/texts.h"

namespace fl {

// Points of a curve, straight between them; outside it stays at the end.
using JobCurve = std::vector<std::pair<float, float>>;
float on_curve(const JobCurve& curve, float x);

// A group that offers jobs on a base.
struct JobClient {
    std::string group;  // lower case
    float weight = 0;
    float low = 0, high = 0;  // the band of difficulty
};

struct JobBoardData {
    int fewest = 0, most = 0;  // offers at once
    std::vector<JobClient> clients;
};

// A sentence with its arguments ("Hostile_group", "TARGET_ZONE" ...).
struct JobPhrase {
    enum class When { Always, Singular, Plural };
    When when = When::Always;  // by the grammatical number of the first group among the arguments
    std::uint32_t ids = 0;
    std::vector<std::string> args;  // lower case
};
using JobText = std::vector<JobPhrase>;

struct JobNode {
    std::vector<int> children;  // of a decision the first is yes, the second no
    std::string decision;       // lower case, "" if it is none
    std::string flag;           // set by passing here, lower case
    bool implemented = true;
    std::set<std::string> offers, hostiles;  // the groups allowed, empty: all
    std::set<std::string> zones;             // the kinds of zone allowed, empty: all
    float low = 0, high = 1e9f;              // difficulty
    float weight = 0;                        // of an end of the tree
    std::vector<JobText> texts;              // one of them is taken
    std::map<std::string, JobText> objectives;
    JobText reward, failure;
};

struct JobSolar {
    std::string nickname, archetype, loadout;
    bool big = false;
    std::set<std::string> groups;
    std::uint32_t name = 0;  // index into the tables of solar names
    float hull = 0, hull_most = 0;
    float low = 0, high = 0;  // difficulty
    int pilots = 1;           // how many of the four gunners it may have, from the easiest up
    std::string only_in;      // the kind of field it needs, "" for none
};

struct JobLoot {
    std::string item, kind;        // kind: "return", "destroy" or "tractor"
    std::set<std::string> groups;  // empty: all
    std::uint32_t name = 0;        // index into the tables of loot names
};

struct JobFormation {
    std::vector<Vec3> big, defensive;
};

struct JobShip {
    std::string arch, loadout, pilot;
    std::set<int> ranks;
};

struct JobGroup {
    std::uint32_t name = 0;  // index into the tables of group names
    std::uint32_t name_ids = 0;
    bool lawful = true, plural = false;
    std::pair<std::uint32_t, std::uint32_t> first_names, last_names;  // ranges of texts
    std::vector<JobShip> fighters;
};

struct JobBook {
    JobCurve pay;                                    // difficulty to credits
    std::vector<std::vector<float>> formation_cost;  // by rank from 1, then by the number of ships from 1
    std::vector<float> story;                        // difficulty by how far the story is, the last one: it is over
    std::map<int, JobNode> nodes;
    std::vector<JobSolar> solars;
    std::vector<JobLoot> loot;
    std::vector<JobFormation> formations;
    std::map<std::string, JobGroup> groups;

    const JobGroup* group(const std::string& name) const;  // nullptr if unknown
};

// A place in a system where a job can be.
struct JobZone {
    std::string nickname, kind;  // kind: "open", "field" or "exclusion"
    Vec3 middle;
    float radius = 0;
    bool lawful = true, unlawful = true;  // the enemies that may be there
    std::uint32_t area = 0;               // index into the tables of zone names, 0: only its sector
    std::string sector;                   // "D-4", as the lines of the original's map cut the system
};

struct JobPlaces {
    std::vector<JobZone> zones;
    std::set<std::string> groups;  // that fly in the system
};

// Throws std::runtime_error if a file is there and cannot be read.
JobBook load_job_book(const Install& install);
JobBoardData load_job_board(const Install& install, const std::string& base);
JobPlaces load_job_places(const Install& install, const Texts& texts, const std::string& system);

// How hard jobs are for somebody who finished these story missions.
float story_difficulty(const JobBook& book, const std::vector<std::string>& done);

// A fight of this difficulty: how many ships of which rank.
struct JobWave {
    int rank = 0, count = 0;
};
// The strengths a group can answer a difficulty with, one of them chosen; count 0 if it has none.
JobWave roll_wave(const JobBook& book, const std::string& group, float difficulty, Dice& dice);

}  // namespace fl
