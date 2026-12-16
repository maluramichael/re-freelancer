#include "data/universe.h"

#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

std::string data_file(const Install& install, const char* key) {
    for (const DataFile& file : install.data_files)
        if (file.key == key && !file.path.empty()) return file.path;
    throw std::runtime_error(std::string("Freelancer.ini names no file for ") + key);
}

Vec3 vector_value(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.size() < 3) return {};
    return {number(entry->values[0]), number(entry->values[1]), number(entry->values[2])};
}

std::uint32_t id_value(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? static_cast<std::uint32_t>(number(entry->values[0])) : 0;
}

SystemObject read_object(const IniSection& section) {
    return {text_value(section, "nickname"), lower(text_value(section, "archetype")), vector_value(section, "pos"),
            vector_value(section, "rotate"), id_value(section, "ids_name")};
}

}  // namespace

std::vector<StarSystem> list_systems(const Install& install) {
    std::vector<StarSystem> systems;
    for (const IniSection& section : parse_ini(read_file(data_file(install, "universe"))))
        if (same_name(section.name, "system"))
            systems.push_back({text_value(section, "nickname"), id_value(section, "strid_name"), {}});
    return systems;
}

StarSystem load_system(const Install& install, const std::string& nickname) {
    const std::string universe = data_file(install, "universe");
    const std::string folder = universe.substr(0, universe.find_last_of("\\/"));
    for (const IniSection& section : parse_ini(read_file(universe))) {
        if (!same_name(section.name, "system") || !same_name(text_value(section, "nickname"), nickname)) continue;
        const std::string path = resolve(folder, text_value(section, "file"));
        if (path.empty()) throw std::runtime_error("missing file of system " + nickname);
        StarSystem system{text_value(section, "nickname"), id_value(section, "strid_name"), {}};
        for (const IniSection& object : parse_ini(read_file(path)))
            if (same_name(object.name, "Object")) system.objects.push_back(read_object(object));
        return system;
    }
    throw std::runtime_error("unknown system: " + nickname);
}

std::map<std::string, Archetype> load_archetypes(const Install& install) {
    std::map<std::string, Archetype> archetypes;
    for (const IniSection& section : parse_ini(read_file(data_file(install, "solar")))) {
        if (!same_name(section.name, "Solar")) continue;
        Archetype archetype{text_value(section, "type"), text_value(section, "DA_archetype"), {}};
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "material_library") && !entry.values.empty())
                archetype.materials.push_back(entry.values[0].text);
        archetypes.emplace(lower(text_value(section, "nickname")), std::move(archetype));
    }
    return archetypes;
}

}  // namespace fl
