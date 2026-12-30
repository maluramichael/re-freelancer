// The population of the systems: which encounters the zones call for and what the encounter files say they consist of.
#include <cstdio>
#include <set>
#include <stdexcept>
#include <string>

#include "data/install.h"
#include "data/population.h"
#include "data/reputation.h"
#include "data/universe.h"
#include "re/test.h"

namespace {

using re::test::check;

fl::IniEntry line(const char* name, std::initializer_list<const char*> values) {
    fl::IniEntry entry{name, {}};
    for (const char* text : values) entry.values.push_back({fl::IniValue::Type::String, 0, 0, text});
    return entry;
}

// The names a zone uses that lead nowhere: encounters without a file, factions the game does not know.
std::string unknown_names(const fl::SystemPopulation& population, const fl::FactionBook& book) {
    std::set<std::string> unknown;
    for (const fl::PopulationZone& zone : population.zones)
        for (const fl::ZoneEncounter& encounter : zone.encounters) {
            const auto file = population.encounters.find(encounter.name);
            if (file == population.encounters.end() || file->second.formations.empty()) unknown.insert(encounter.name);
            for (const auto& faction : encounter.factions)
                if (!book.find(faction.first)) unknown.insert(faction.first);
        }
    std::string names;
    for (const std::string& name : unknown) names += " " + name;
    return names;
}

size_t zones_with_encounters(const fl::SystemPopulation& population) {
    size_t zones = 0;
    for (const fl::PopulationZone& zone : population.zones) zones += !zone.encounters.empty();
    return zones;
}

RE_TEST(population_factions_belong_to_the_encounter_before) {
    const fl::IniSection zone{"Zone",
                              {line("nickname", {"Zone_A"}), line("density", {"6"}), line("path_label", {"Navy", "1"}),
                               line("encounter", {"Area_Defend", "11", "0.25"}), line("faction", {"LI_N_GRP", "0.75"}),
                               line("faction", {"li_p_grp", "0.25"}), line("encounter", {"area_scout", "3", "0.5"}),
                               line("faction", {"fc_x_grp", "1"})}};
    const fl::SystemPopulation read = fl::read_population({{"SystemInfo", {}}, zone});
    check(read.zones.size() == 1, "one zone");
    const fl::PopulationZone& got = read.zones[0];
    check(got.nickname == "zone_a" && got.density == 6 && got.path == std::vector<std::string>{"Navy", "1"},
          "the values of the zone");
    check(got.encounters.size() == 2 && got.encounters[0].name == "area_defend" && got.encounters[0].difficulty == 11 &&
              got.encounters[0].weight == 0.25f,
          "the encounters in their order");
    check(got.encounters[0].factions.size() == 2 && got.encounters[0].factions[0].first == "li_n_grp" &&
              got.encounters[1].factions.size() == 1 && got.encounters[1].factions[0].first == "fc_x_grp",
          "each faction belongs to the encounter before it");

    fl::IniSection crowded{"Zone", {}};
    crowded.entries.assign(65, line("encounter", {"a", "1", "1"}));
    bool threw = false;
    try {
        fl::read_population({crowded});
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "a zone with 65 encounters is broken");
}

RE_TEST_DATA(data_population_of_new_york) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::SystemPopulation population = fl::load_population(install, "Li01");
    check(zones_with_encounters(population) > 0, "New York has zones with encounters");
    const std::string unknown = unknown_names(population, fl::load_factions(install));
    check(unknown.empty(), "every encounter has its file and every faction is known:" + unknown);
    std::printf("     Li01: %zu zones, %zu with encounters, %zu encounter files\n", population.zones.size(),
                zones_with_encounters(population), population.encounters.size());
}

RE_TEST_DATA(data_population_of_every_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FactionBook book = fl::load_factions(install);
    size_t systems = 0, zones = 0, crowded = 0, encounters = 0, files = 0;
    std::set<std::string> ship_classes;
    std::string unknown;
    size_t empty_permutations = 0;
    for (const fl::StarSystem& system : fl::list_systems(install)) {
        const fl::SystemPopulation population = fl::load_population(install, system.nickname);
        const std::string names = unknown_names(population, book);
        if (!names.empty()) unknown += " " + system.nickname + ":" + names;
        ++systems;
        zones += population.zones.size();
        crowded += zones_with_encounters(population);
        files += population.encounters.size();
        for (const fl::PopulationZone& zone : population.zones) encounters += zone.encounters.size();
        for (const auto& encounter : population.encounters) {
            for (const fl::Permutation& permutation : encounter.second.permutations)
                empty_permutations += permutation.formations.empty() || permutation.weight <= 0;
            for (const fl::EncounterFormation& formation : encounter.second.formations)
                for (const fl::EncounterWing& wing : formation.wings) ship_classes.insert(wing.ship_class);
        }
    }
    std::printf("     %zu systems, %zu zones, %zu with encounters, %zu encounters, %zu files named\n", systems, zones,
                crowded, encounters, files);
    std::printf("     ship classes:");
    for (const std::string& name : ship_classes) std::printf(" %s", name.c_str());
    std::printf("\n");
    check(unknown.empty(), "every encounter has its file and every faction is known:" + unknown);
    check(empty_permutations == 0, "every permutation has a list and a weight: " + std::to_string(empty_permutations));
    check(crowded > 0 && !ship_classes.empty(), "the systems have a population");
}

}  // namespace
