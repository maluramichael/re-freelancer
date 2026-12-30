#include "data/population.h"

#include <stdexcept>

#include "core/files.h"
#include "core/math.h"
#include "core/text.h"
#include "data/universe.h"

namespace fl {
namespace {

// The game's own files stay far below these (10 encounters in a zone, 4 wings, 3 ships in a wing).
constexpr size_t kMostZones = 10000;
constexpr size_t kMostPerList = 64;  // encounters, factions, formations, wings, permutations
constexpr int kMostShips = 32;       // in a wing

template <class T>
T& append(std::vector<T>& list, const char* what, size_t most = kMostPerList) {
    if (list.size() >= most) throw std::runtime_error(std::string("too many ") + what);
    list.emplace_back();
    return list.back();
}

std::string text_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? lower(entry.values[i].text) : std::string();
}

// A value that names something, so a number stays a whole number.
std::string written(const IniValue& value) {
    return value.type == IniValue::Type::String ? value.text : std::to_string(to_int(number(value)));
}

float number_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? number(entry.values[i]) : 0.0f;
}

PopulationZone read_population_zone(const IniSection& section) {
    PopulationZone zone;
    zone.nickname = nickname_of(section);
    zone.shape = read_zone(section);
    zone.density = to_int(value_of(section, "density"));
    zone.closed = zone.density == 0 && find_entry(section, "density");
    zone.lane = find_entry(section, "lane_id") != nullptr;
    zone.additive = !same_name(text_value(section, "population_additive"), "false");
    zone.max_battle = to_int(value_of(section, "max_battle_size"));
    zone.toughness = to_int(value_of(section, "toughness"));
    zone.repop_seconds = value_of(section, "repop_time");
    zone.relief_seconds = value_of(section, "relief_time");
    for (const IniEntry& entry : section.entries) {
        if (same_name(entry.name, "path_label")) {
            for (const IniValue& value : entry.values) zone.path.push_back(written(value));
        } else if (same_name(entry.name, "encounter")) {
            ZoneEncounter& encounter = append(zone.encounters, "encounters in a zone");
            encounter.name = text_at(entry, 0);
            encounter.difficulty = to_int(number_at(entry, 1));
            encounter.weight = number_at(entry, 2);
        } else if (same_name(entry.name, "faction") && !zone.encounters.empty()) {
            append(zone.encounters.back().factions, "factions of an encounter") = {text_at(entry, 0),
                                                                                   number_at(entry, 1)};
        }
    }
    return zone;
}

EncounterFormation read_formation(const IniSection& section) {
    EncounterFormation formation;
    for (const IniEntry& entry : section.entries) {
        if (same_name(entry.name, "ship_by_class")) {
            EncounterWing& wing = append(formation.wings, "wings in a formation");
            wing.at_least = to_int(number_at(entry, 0));
            wing.at_most = to_int(number_at(entry, 1));
            wing.ship_class = text_at(entry, 2);
            if (wing.at_least < 0 || wing.at_most < wing.at_least || wing.at_most > kMostShips)
                throw std::runtime_error("wrong number of ships in a wing");
        } else if (same_name(entry.name, "pilot_job") && !formation.wings.empty()) {
            formation.wings.back().pilot_job = text_at(entry, 0);
        } else if (same_name(entry.name, "formation_by_class") || same_name(entry.name, "formation")) {
            formation.formation = text_at(entry, 0);
        } else if (same_name(entry.name, "behavior")) {
            formation.behavior = text_at(entry, 0);
        }
    }
    return formation;
}

Encounter read_encounter(const std::vector<IniSection>& file) {
    Encounter encounter;
    for (const IniSection& section : file) {
        if (same_name(section.name, "EncounterFormation"))
            append(encounter.formations, "formations") = read_formation(section);
        if (!same_name(section.name, "Creation")) continue;
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "permutation")) continue;
            Permutation& permutation = append(encounter.permutations, "permutations");
            if (!entry.values.empty()) permutation.formations = written(entry.values[0]);
            permutation.weight = number_at(entry, 1);
            permutation.seconds = number_at(entry, 2);
        }
    }
    return encounter;
}

}  // namespace

SystemPopulation read_population(const std::vector<IniSection>& system) {
    SystemPopulation population;
    for (const IniSection& section : system)
        if (same_name(section.name, "Zone"))
            append(population.zones, "zones", kMostZones) = read_population_zone(section);
    return population;
}

SystemPopulation load_population(const Install& install, const std::string& system) {
    const std::vector<IniSection> sections = read_system(install, system);
    std::string reading = "system " + system;
    try {
        SystemPopulation population = read_population(sections);
        for (const IniSection& section : sections) {
            if (!same_name(section.name, "EncounterParameters")) continue;
            const std::string name = text_value(section, "filename");
            const std::string path = resolve(install.data_dir, name);
            reading = "encounter file " + name;
            if (path.empty()) throw std::runtime_error("missing");
            population.encounters.emplace(nickname_of(section), read_encounter(parse_ini(read_file(path))));
        }
        return population;
    } catch (const std::exception& error) {
        throw std::runtime_error(reading + ": " + error.what());
    }
}

}  // namespace fl
