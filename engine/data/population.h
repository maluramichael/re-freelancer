// Who flies around a star system outside the missions: the zones that call for encounters and the encounter files that
// say what they consist of (docs/formate/space.md). Only read, what the values do is not decided here.
#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "assets/ini.h"
#include "data/fields.h"
#include "data/install.h"

namespace fl {

struct ZoneEncounter {
    std::string name;  // of an [EncounterParameters] section, lower case
    int difficulty = 0;
    float weight = 0;
    std::vector<std::pair<std::string, float>> factions;  // group (lower case) and weight
};

struct PopulationZone {
    std::string nickname;  // lower case
    Zone shape;
    int density = 0, max_battle = 0, toughness = 0;
    bool closed = false;   // density = 0 is written: nobody appears here
    bool lane = false;     // of a trade lane (lane_id)
    bool additive = true;  // population_additive: creates ships while the player is still outside
    double repop_seconds = 0, relief_seconds = 0;
    std::vector<std::string> path;  // the values of path_label
    std::vector<ZoneEncounter> encounters;
};

struct EncounterWing {
    std::string ship_class;  // lower case
    int at_least = 0, at_most = 0;
    std::string pilot_job;  // lower case
};

// One [EncounterFormation] of an encounter file.
struct EncounterFormation {
    std::vector<EncounterWing> wings;
    std::string formation, behavior;  // lower case
};

// A [Creation] permutation line (docs/original-population.md).
struct Permutation {
    std::string formations;  // the list as written: numbers of formations, for example "0* + 1"
    float weight = 0;
    double seconds = 0;  // until another one is drawn, 0 = every time
};

struct Encounter {
    std::vector<EncounterFormation> formations;
    std::vector<Permutation> permutations;
};

struct SystemPopulation {
    std::vector<PopulationZone> zones;
    std::map<std::string, Encounter> encounters;  // by the name the zones use
};

// The [Zone] sections of a system file. Throws std::runtime_error if there are too many of anything.
SystemPopulation read_population(const std::vector<IniSection>& system);
// Also reads the encounter files the system names. Throws std::runtime_error, naming the broken file.
SystemPopulation load_population(const Install& install, const std::string& system);

}  // namespace fl
