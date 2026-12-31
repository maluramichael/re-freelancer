#include "data/universe.h"

#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

Vec3 vector_value(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.size() < 3) return {};
    return {number(entry->values[0]), number(entry->values[1]), number(entry->values[2])};
}

std::uint32_t id_value(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? static_cast<std::uint32_t>(to_int(number(entry->values[0]))) : 0;
}

SystemObject read_object(const IniSection& section) {
    SystemObject object{text_value(section, "nickname"), lower(text_value(section, "archetype")),
                        vector_value(section, "pos"), vector_value(section, "rotate"), id_value(section, "ids_name")};
    if (const IniEntry* atmosphere = find_entry(section, "atmosphere_range"))
        if (!atmosphere->values.empty()) object.atmosphere = number(atmosphere->values[0]);
    object.dock_with = text_value(section, "dock_with");
    object.faction = text_value(section, "reputation");
    object.parent = text_value(section, "parent");
    object.prev_ring = text_value(section, "prev_ring");
    object.next_ring = text_value(section, "next_ring");
    object.loadout = lower(text_value(section, "loadout"));
    object.jump_effect = lower(text_value(section, "jump_effect"));
    if (const IniEntry* jump = find_entry(section, "goto"))
        if (jump->values.size() >= 2) {
            object.goto_system = jump->values[0].text;
            object.goto_object = jump->values[1].text;
            if (jump->values.size() > 2) object.goto_tunnel = lower(jump->values[2].text);
        }
    return object;
}

Archetype read_archetype(const IniSection& section) {
    Archetype archetype;
    archetype.type = text_value(section, "type");
    archetype.model = text_value(section, "DA_archetype");
    archetype.opens = text_value(section, "open_anim");
    archetype.loadout = lower(text_value(section, "loadout"));
    archetype.lod_ranges = numbers(section, "LODranges");
    for (const IniEntry& entry : section.entries) {
        if (entry.values.empty()) continue;
        if (same_name(entry.name, "material_library")) archetype.materials.push_back(entry.values[0].text);
        if (same_name(entry.name, "solar_radius")) archetype.solar_radius = number(entry.values[0]);
        if (same_name(entry.name, "docking_camera")) archetype.docking_camera = number(entry.values[0]) != 0;
        if (same_name(entry.name, "docking_sphere") && entry.values.size() >= 3)
            archetype.docks.push_back({entry.values[0].text, entry.values[1].text, number(entry.values[2]),
                                       entry.values.size() > 3 ? entry.values[3].text : std::string()});
    }
    return archetype;
}

}  // namespace

std::string data_file(const Install& install, const char* key) {
    std::string named;
    for (const DataFile& file : install.data_files) {
        if (file.key != key) continue;
        if (!file.path.empty()) return file.path;
        named = file.name;
    }
    if (!named.empty()) missing_file(named);
    throw std::runtime_error(std::string("Freelancer.ini names no file for ") + key + " (check your installation)");
}

std::string base_title(const std::map<std::string, Base>& bases, const Texts& texts, const std::string& base) {
    const auto found = bases.find(lower(base));
    const std::string name = found == bases.end() ? "" : texts.name(found->second.name);
    return name.empty() ? base : name;
}

std::map<std::string, Base> load_bases(const Install& install) {
    std::map<std::string, Base> bases;
    for (const IniSection& section : parse_ini(read_file(data_file(install, "universe"))))
        if (same_name(section.name, "Base"))
            bases.emplace(lower(text_value(section, "nickname")),
                          Base{text_value(section, "system"), id_value(section, "strid_name")});
    return bases;
}

std::vector<StarSystem> list_systems(const Install& install) {
    std::vector<StarSystem> systems;
    for (const IniSection& section : parse_ini(read_file(data_file(install, "universe"))))
        if (same_name(section.name, "system"))
            systems.push_back({text_value(section, "nickname"), id_value(section, "strid_name"), {}});
    return systems;
}

// ponytail: the order of the three turns (z, then x, then y) is taken over from Librelancer, not checked in the game.
Mat4 turned(Vec3 degrees) {
    const Vec3 r = degrees * (3.14159265f / 180.0f);
    return rotation_y(r.y) * rotation_x(r.x) * rotation_z(r.z);
}

std::vector<IniSection> read_system(const Install& install, const std::string& nickname) {
    const std::string universe = data_file(install, "universe");
    const std::string folder = universe.substr(0, universe.find_last_of("\\/"));
    for (const IniSection& section : parse_ini(read_file(universe))) {
        if (!same_name(section.name, "system") || !same_name(text_value(section, "nickname"), nickname)) continue;
        const std::string path = resolve(folder, text_value(section, "file"));
        if (path.empty()) missing_file(text_value(section, "file"));
        return parse_ini(read_file(path));
    }
    throw std::runtime_error("unknown system: " + nickname);
}

StarSystem load_system(const Install& install, const std::string& nickname) {
    const std::vector<IniSection> sections = read_system(install, nickname);
    for (const StarSystem& listed : list_systems(install)) {
        if (!same_name(listed.nickname, nickname)) continue;
        StarSystem system = listed;
        for (const IniSection& object : sections)
            if (same_name(object.name, "Object")) system.objects.push_back(read_object(object));
        return system;
    }
    throw std::runtime_error("unknown system: " + nickname);
}

std::map<std::string, Archetype> load_archetypes(const Install& install) {
    std::map<std::string, Archetype> archetypes;
    for (const IniSection& section : parse_ini(read_file(data_file(install, "solar")))) {
        if (!same_name(section.name, "Solar")) continue;
        archetypes.emplace(lower(text_value(section, "nickname")), read_archetype(section));
    }
    return archetypes;
}

}  // namespace fl
